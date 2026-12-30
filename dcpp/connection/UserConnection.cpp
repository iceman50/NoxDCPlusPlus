/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "stdinc.h"
#include <dcpp/connection/UserConnection.h>

#include <dcpp/protocol/AdcCommand.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/hub/NmdcHub.h>
#include <dcpp/core/header/format.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/transfer/private/PrivateTransferProtocol.h>
#include <dcpp/message/RichText.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/text/StringTokenizer.h>
#include <dcpp/transfer/Transfer.h>

namespace dcpp {

const string UserConnection::FEATURE_MINISLOTS = "MiniSlots";
const string UserConnection::FEATURE_XML_BZLIST = "XmlBZList";
const string UserConnection::FEATURE_ADCGET = "ADCGet";
const string UserConnection::FEATURE_ZLIB_GET = "ZLIG";
const string UserConnection::FEATURE_ZSTD_GET = "ZST1";
const string UserConnection::FEATURE_TTHL = "TTHL";
const string UserConnection::FEATURE_TTHF = "TTHF";
const string UserConnection::FEATURE_ADC_BAS0 = "BAS0";
const string UserConnection::FEATURE_ADC_BASE = "BASE";
const string UserConnection::FEATURE_ADC_BZIP = "BZIP";
const string UserConnection::FEATURE_ADC_TIGR = "TIGR";
const string UserConnection::FEATURE_ADC_CPMI = "CPMI";
const string UserConnection::FEATURE_ADC_MCN1 = "MCN1";
const string UserConnection::FEATURE_ADC_RTF0 = "RTF0";
const string UserConnection::FEATURE_ADC_PFT1 = pft::FEATURE;

const string UserConnection::FILE_NOT_AVAILABLE = "File Not Available";

const string UserConnection::UPLOAD = "Upload";
const string UserConnection::DOWNLOAD = "Download";

void UserConnection::on(BufferedSocketListener::Line, const string& aLine) noexcept {
	if(aLine.empty()) {
		// Only NMDC chat channels report these.
		if(getState() == STATE_CHANNEL_WAIT) {
			fire(UserConnectionListener::ChannelConfirmed(), this);
		} else if(getState() == STATE_CMD) {
			setLastActivity(GET_TICK());
		}
		return;
	}

	// Once an NMDC chat channel is open; its handshake is that of any NMDC connection.
	if(channelRole != CHANNEL_NONE && getState() == STATE_CMD) {
		onChannelLine(aLine);
		return;
	}

	// Dispatch before *any* plugin/debug hook. A typed control record cannot be
	// smuggled into an ordinary chat message, nor can a private GET reach the
	// public share resolver. During the handshake normal SUP/INF still apply.
	const bool privateLine = aLine.compare(0, 4, "CPFT") == 0;
	const bool privateData =
		isSet(FLAG_PRIVATE_TRANSFER) && getState() != STATE_CONNECT && getState() != STATE_SUPNICK && getState() != STATE_INF;
	if(privateLine || privateData) {
		if(aLine.size() > pft::MAX_LINE || !isPrivateTransferSecure() || !isSet(FLAG_SUPPORTS_PFT1) ||
			(!isSet(FLAG_PM) && !isSet(FLAG_PRIVATE_TRANSFER))) {
			disconnect(true);
			return;
		}
		fire(UserConnectionListener::PrivateTransfer(), this, aLine);
		return;
	}
	if(isSet(FLAG_PM) && (aLine.compare(0, 4, "CGET") == 0 || aLine.compare(0, 4, "CSND") == 0 || aLine.compare(0, 4, "CGFI") == 0)) {
		disconnect(true);
		return;
	}

	if(aLine.length() < 2) {
		fire(UserConnectionListener::ProtocolError(), this, _("Invalid data"));
		return;
	}

	if(aLine[0] == '$' && ((isSet(FLAG_PM) && channelRole == CHANNEL_NONE) || isSet(FLAG_PRIVATE_TRANSFER))) {
		disconnect(true);
		return;
	}
	if(aLine[0] == '$')
		setFlag(FLAG_NMDC);

	// Plugins see the line only here, after the private transfer records above, which they never see.
	if(auto* plugins = PluginManager::getInstance(); plugins->wants(DCAPI2_EV_NET_PEER_IN)) {
		const auto verdict = plugins->peerLine(*this, false, aLine.data(), aLine.size());
		if(verdict.consumed())
			return;
		if(verdict.replaced()) {
			if(!verdict.data.empty())
				onLine(verdict.data);
			return;
		}
	}
	onLine(aLine);
}

void UserConnection::onLine(const string& aLine) noexcept {
	if(aLine[0] == 'C' && !isSet(FLAG_NMDC)) {
		if(!Text::validateUtf8(aLine)) {
			fire(UserConnectionListener::ProtocolError(), this, _("Non-UTF-8 data in an ADC connection"));
			return;
		}
		processAdcCommand(aLine, false);
		return;
	} else if(!isSet(FLAG_NMDC)) {
		fire(UserConnectionListener::ProtocolError(), this, _("Invalid data"));
		return;
	}

	string cmd;
	string param;

	string::size_type x;

	if( (x = aLine.find(' ')) == string::npos) {
		cmd = aLine;
	} else {
		cmd = aLine.substr(0, x);
		param = aLine.substr(x+1);
	}

	if(cmd == "$MyNick") {
		if(!param.empty())
			fire(UserConnectionListener::MyNick(), this, param);
	} else if(cmd == "$Direction") {
		x = param.find(" ");
		if(x != string::npos) {
			fire(UserConnectionListener::Direction(), this, param.substr(0, x), param.substr(x+1));
		}
	} else if(cmd == "$Error") {
		if(Util::stricmp(param.c_str(), FILE_NOT_AVAILABLE) == 0 ||
			param.rfind(/*path/file*/" no more exists") != string::npos) {
			fire(UserConnectionListener::FileNotAvailable(), this);
		} else {
			fire(UserConnectionListener::ProtocolError(), this, param);
		}
	} else if(cmd == "$GetListLen") {
		fire(UserConnectionListener::GetListLength(), this);
	} else if(cmd == "$Get") {
		x = param.find('$');
		if(x != string::npos) {
			fire(UserConnectionListener::Get(), this, Text::nmdcToUtf8(param.substr(0, x), encoding), std::max<int64_t>(Util::toInt64(param.substr(x+1)), 0) - 1);
		}
	} else if(cmd == "$Key") {
		if(!param.empty())
			fire(UserConnectionListener::Key(), this, param);
	} else if(cmd == "$Lock") {
		if(!param.empty()) {
			x = param.find(" Pk=");
			if(x != string::npos) {
				fire(UserConnectionListener::CLock(), this, param.substr(0, x), param.substr(x + 4));
			} else {
				// Workaround for faulty linux clients...
				x = param.find(' ');
				if(x != string::npos) {
					setFlag(FLAG_INVALIDKEY);
					fire(UserConnectionListener::CLock(), this, param.substr(0, x), Util::emptyString);
				} else {
					fire(UserConnectionListener::CLock(), this, param, Util::emptyString);
				}
			}
		}
	} else if(cmd == "$Send") {
		fire(UserConnectionListener::Send(), this);
	} else if(cmd == "$MaxedOut") {
		fire(UserConnectionListener::MaxedOut(), this, param);
	} else if(cmd == "$Supports") {
		if(!param.empty()) {
			fire(UserConnectionListener::Supports(), this, StringTokenizer<string>(param, ' ').getTokens());
		}
	} else if(cmd.compare(0, 4, "$ADC") == 0) {
		processAdcCommand(aLine, true);
	} else {
		fire(UserConnectionListener::ProtocolError(), this, _("Invalid data"));
	}
}

void UserConnection::connect(const string& aServer, const string& aPort, const string& localPort, BufferedSocket::NatRoles natRole, UserPtr user) {
	dcassert(!socket);

	port = aPort;
	socket = BufferedSocket::getSocket(0);
	socket->addListener(this);
	if(channelRole == CHANNEL_CONNECTOR) {
		socket->setReportEmptyLines();
	}

	// Keep the user we are connecting to, so the INF handler rejects a peer that answers with
	// another user's CID. Without it, any user could send a connection request and then claim
	// to be someone else: take over their private chat, upload slot or download source.
	// Keyprints are still checked after INF for both directions (@see UserConnection::accept).
	if(user) {
		setUser(user);
	}

	socket->connect(aServer, aPort, localPort, natRole, secure, true, true);
}

void UserConnection::accept(const Socket& aServer, bool deferHandshake) {
	dcassert(!socket);
	socket = BufferedSocket::getSocket(0);
	socket->addListener(this);

	// Technically only one side needs to verify KeyPrint, also since we most likely requested to be connected to (and we have insufficent info otherwise) deal with TLS options check post handshake
	// -> SSLSocket::verifyKeyprint does full certificate verification after INF
	setPort(std::to_string(socket->accept(aServer, secure, true, Util::emptyString, deferHandshake)));
}

void UserConnection::inf(bool withToken, int mcnSlots) {
	AdcCommand c(AdcCommand::CMD_INF);
	c.addParam("ID", ClientManager::getInstance()->getMyCID().toBase32());
	if(mcnSlots > 0) {
		c.addParam("CO", Util::toString(mcnSlots));
	}
	if(withToken) {
		c.addParam("TO", getToken());
	}
	if(isSet(FLAG_PM)) {
		c.addParam("PM", "1");
	}
	if(isSet(FLAG_PRIVATE_TRANSFER))
		c.addParam("PF", pft::DRAFT);
	send(c);
}

void UserConnection::sup(const StringList& features) {
	AdcCommand c(AdcCommand::CMD_SUP);
	for(auto& i: features)
		c.addParam(i);
	send(c);
}

void UserConnection::supports(const StringList& feat) {
	string x;
	for(auto& i: feat) {
		x+= i + ' ';
	}
	send("$Supports " + x + '|');
}

void UserConnection::get(const string& aType, const string& aName, const int64_t aStart, const int64_t aBytes) {
	send(AdcCommand(AdcCommand::CMD_GET).addParam(aType).addParam(aName).addParam(Util::toString(aStart)).addParam(Util::toString(aBytes)));
}

void UserConnection::snd(const string& aType, const string& aName, const int64_t aStart, const int64_t aBytes) {
	send(AdcCommand(AdcCommand::CMD_SND).addParam(aType).addParam(aName).addParam(Util::toString(aStart)).addParam(Util::toString(aBytes)));
}

bool UserConnection::pm(const string& original, bool thirdPerson, bool explicitRichText) {
	// Plugins may change or consume what is sent (none of their code runs under a lock of ours).
	string changed;
	const string* body = &original;
	if(auto* plugins = PluginManager::getInstance(); plugins->wants(DCAPI2_EV_PM_OUT)) {
		changed = original;
		if(plugins->pm(DCAPI2_EV_PM_OUT, getHintedUser(), changed))
			return true;
		body = &changed;
	}
	const string& message = *body;

	if(isSet(FLAG_NMDC)) {
		// An NMDC chat channel carries plain UTF-8 text, whatever the hub's encoding is.
		if(explicitRichText || channelRole == CHANNEL_NONE || getState() != STATE_CMD)
			return false;
		const auto text = thirdPerson ? "/me " + message : message;
		send("$MSG " + NmdcHub::escape(text) + '|');
		handleNmdcPM(text, true);
		return true;
	}

	string preparedMessage = message;
	const bool richText = supportsRTF0() &&
		RichText::prepareOutgoingMessage(preparedMessage, explicitRichText, getHubUrl(),
			getUser() ? getUser()->getCID() : CID());
	if(explicitRichText && !richText)
		return false;

	AdcCommand c(AdcCommand::CMD_MSG);
	c.addParam(preparedMessage);
	if(thirdPerson)
		c.addParam("ME", "1");
	if(richText)
		c.addParam("RT", "1");
	send(c);

	// simulate an echo message.
	handlePM(c, true);
	return true;
}

void UserConnection::pmi(const char* name, const string& value) {
	send(AdcCommand(AdcCommand::CMD_PMI).addParam(name, value));
}

bool UserConnection::getProtocolState(AdcCommand::ProtocolState& protocolState) const noexcept {
	switch(getState()) {
	case STATE_CONNECT:
	case STATE_SUPNICK:
		protocolState = AdcCommand::STATE_PROTOCOL;
		return true;
	case STATE_INF:
		protocolState = AdcCommand::STATE_IDENTIFY;
		return true;
	case STATE_GET:
	case STATE_SEND:
	case STATE_SND:
	case STATE_IDLE:
	case STATE_CMD:
		protocolState = AdcCommand::STATE_NORMAL;
		return true;
	case STATE_RUNNING:
		protocolState = AdcCommand::STATE_DATA;
		return true;
	default:
		return false;
	}
}

bool UserConnection::processAdcCommand(const string& line, bool nmdc) noexcept {
	try {
		AdcCommand command(line, nmdc);
		AdcCommand::ProtocolState protocolState = AdcCommand::STATE_DATA;
		if(!getProtocolState(protocolState) || !command.isValidFor(protocolState, AdcCommand::CONTEXT_CLIENT)) {
			bool validInAnotherState = false;
			for(auto candidate: { AdcCommand::STATE_PROTOCOL, AdcCommand::STATE_IDENTIFY, AdcCommand::STATE_VERIFY,
				AdcCommand::STATE_NORMAL, AdcCommand::STATE_DATA })
			{
				validInAnotherState = validInAnotherState || command.isValidFor(candidate, AdcCommand::CONTEXT_CLIENT);
			}

			if(validInAnotherState) {
				dcdebug("C-C ADC command %.4s received in invalid state %d\n", command.getFourCC().c_str(), static_cast<int>(protocolState));
				if(protocolState != AdcCommand::STATE_DATA) {
					AdcCommand error(AdcCommand::SEV_FATAL, AdcCommand::ERROR_BAD_STATE, "Invalid state");
					error.addParam("FC", command.getFourCC());
					send(error);
				}
				disconnect();
			}
			return false;
		}

		dispatch(command);
		return true;
	} catch(const ParseException&) {
		dcdebug("Invalid C-C ADC command: %.50s\n", line.c_str());
		return false;
	}
}

void UserConnection::send(const AdcCommand& command) {
	AdcCommand::ProtocolState protocolState;
	if(!getProtocolState(protocolState) || !command.isValidFor(protocolState, AdcCommand::CONTEXT_CLIENT)) {
		dcdebug("Refusing invalid or out-of-state C-C ADC command %.4s in state %d\n",
			command.getFourCC().c_str(), static_cast<int>(getState()));
		return;
	}
	const auto line = command.toString(0, isSet(FLAG_NMDC));
	send(line);
}

void UserConnection::sendPrivate(const string& line) {
	if(!socket || !isPrivateTransferSecure() || !isSet(FLAG_SUPPORTS_PFT1) || line.empty() || line.size() > pft::MAX_LINE + 1 ||
		line.back() != '\n' || line.find('\n') != line.size() - 1 || line.find('\r') != string::npos || line.find('\0') != string::npos ||
		(!isSet(FLAG_PM) && !isSet(FLAG_PRIVATE_TRANSFER)))
		throw pft::ProtocolException("Private Send requires an authenticated private channel");
	if(line.compare(0, 5, "CPFT ") != 0 &&
		(!isSet(FLAG_PRIVATE_TRANSFER) || (line.compare(0, 5, "CGET ") != 0 && line.compare(0, 5, "CSND ") != 0)))
		throw pft::ProtocolException("Invalid private transfer command");
	socket->write(line.data(), line.size());
}

bool UserConnection::sendRaw(const string& raw) {
	if(isSet(FLAG_NMDC)) {
		send(raw);
		return true;
	}

	string line = raw;
	while(!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
		line.pop_back();
	}
	try {
		AdcCommand command(line);
		AdcCommand::ProtocolState protocolState;
		if(!getProtocolState(protocolState) || !command.isValidFor(protocolState, AdcCommand::CONTEXT_CLIENT)) {
			dcdebug("Refusing invalid or out-of-state raw C-C ADC command %.4s\n", line.c_str());
			return false;
		}
		send(command);
		return true;
	} catch(const ParseException&) {
		dcdebug("Refusing malformed raw C-C ADC command: %.50s\n", line.c_str());
		return false;
	}
}

void UserConnection::handle(AdcCommand::MSG t, const AdcCommand& c) {
	if(state != UserConnection::STATE_CMD || !isSet(FLAG_PM)) {
		disconnect(true);
		return;
	}

	handlePM(c, false);

	fire(t, this, c);
}

void UserConnection::handle(AdcCommand::PMI t, const AdcCommand& c) {
	if(state != UserConnection::STATE_CMD || !isSet(FLAG_PM)) {
		disconnect(true);
		return;
	}

	fire(t, this, c);
}

void UserConnection::handle(AdcCommand::STA t, const AdcCommand& c) {
	if(c.getParameters().size() >= 2) {
		const string& code = c.getParam(0);
		if(!code.empty() && code[0] - '0' == AdcCommand::SEV_FATAL) {
			fire(UserConnectionListener::ProtocolError(), this, c.getParam(1));
			return;
		}
	}

	fire(t, this, c);
}

void UserConnection::onChannelLine(const string& received) noexcept {
	setLastActivity(GET_TICK());
	string replacement;
	const string* current = &received;
	if(auto* plugins = PluginManager::getInstance(); plugins->wants(DCAPI2_EV_NET_PEER_IN)) {
		auto verdict = plugins->peerLine(*this, false, received.data(), received.size());
		if(verdict.consumed())
			return;
		if(verdict.replaced()) {
			if(verdict.data.empty())
				return;
			replacement = std::move(verdict.data);
			current = &replacement;
		}
	}
	const string& aLine = *current;

	const auto space = aLine.find(' ');
	const auto command = aLine.substr(0, space);

	if(command == "$MSG") {
		if(getState() != STATE_CMD || space == string::npos || !Text::validateUtf8(aLine)) {
			disconnect(true);
			return;
		}
		handleNmdcPM(NmdcHub::unescape(aLine.substr(space + 1)), false);
		return;
	}

	if(command == "$FILE") {
		onChannelFile(aLine);
		return;
	}
	if(aLine == "$Close transfer") {
		// Both users are passive, and a file transfer between them needs the ports of this channel.
		dropNow();
		return;
	}

	// Files don't go over a chat channel.
	static const char* const fileCommands[] = { "$ADCGET", "$ADCSND", "$Get", "$Send", "$GetListLen", "$GetBlock",
		"$GetZBlock", "$UGetBlock", "$UGetZBlock" };
	const bool fileCommand = std::any_of(std::begin(fileCommands), std::end(fileCommands),
		[&](const char* c) { return command == c; });
	if(fileCommand) {
		error("No files on a chat channel");
		disconnect();
		return;
	}

	// Other commands belong to extensions we don't have.
	if(command == "$Error" || aLine[0] != '$') {
		disconnect(true);
	}
}

void UserConnection::onChannelFile(const string& aLine) noexcept {
	// "$FILE TTH size name": a file of the chat, such as a picture. We don't fetch it over the channel;
	// it is shown as a magnet link, which gets it like any other file of the sender.
	const auto tth = aLine.find(' ') + 1;
	const auto size = aLine.find(' ', tth) + 1;
	const auto name = size ? aLine.find(' ', size) + 1 : 0;
	if(getState() != STATE_CMD || !tth || !size || !name || !Text::validateUtf8(aLine)) {
		return;
	}
	const auto root = aLine.substr(tth, size - tth - 1);
	const auto bytes = aLine.substr(size, name - size - 1);
	const auto fileName = NmdcHub::unescape(aLine.substr(name));
	if(root.size() != 39 || root.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567") != string::npos ||
		bytes.empty() || bytes.size() > 18 || bytes.find_first_not_of("0123456789") != string::npos ||
		fileName.empty())
	{
		return;
	}
	handleNmdcPM(RichText::makeAttachmentMagnet(fileName, root, Util::toInt64(bytes)), false);
}

void UserConnection::handleNmdcPM(string message, bool echo) noexcept {
	const bool thirdPerson = message.compare(0, 4, "/me ") == 0;
	if(thirdPerson) {
		message.erase(0, 4);
	}
	deliverPM(message, echo, thirdPerson, 0, false);
}

void UserConnection::handlePM(const AdcCommand& c, bool echo) noexcept {
	auto message = c.getParam(0);
	const bool richText = RichText::prepareIncomingMessage(message,
		supportsRTF0() && c.hasFlag("RT", 1));
	string tmp;
	deliverPM(message, echo, c.hasFlag("ME", 1), c.getParam("TS", 1, tmp) ? Util::toInt64(tmp) : 0, richText);
}

void UserConnection::deliverPM(const string& original, bool echo, bool thirdPerson, int64_t timestamp, bool richText) noexcept {
	auto cm = ClientManager::getInstance();

	// Plugins see what others send (not what an ignored user sends, and not our own echo, which they saw on its
	// way out) and may change it or keep it back. None of their code runs under the lock.
	string changed;
	const string* body = &original;
	if(auto* plugins = PluginManager::getInstance(); !echo && plugins->wants(DCAPI2_EV_PM_IN)) {
		{
			auto lock = cm->lock();
			auto sender = cm->findOnlineUserHint(user->getCID(), hubUrl);
			if(sender && sender->getIdentity().noChat())
				return;
		}
		changed = original;
		if(plugins->pm(DCAPI2_EV_PM_IN, getHintedUser(), changed))
			return;
		body = &changed;
	}
	const string& message = *body;

	auto lock = cm->lock();
	auto peer = cm->findOnlineUserHint(user->getCID(), hubUrl);
	auto me = cm->findOnlineUserHint(cm->getMe()->getCID(), hubUrl);
	// null pointers allowed here as the conn may be going on without hubs.
	const auto mentionNick = me ? me->getIdentity().getNick() : SETTING(NICK);

	if(echo) {
		std::swap(peer, me);
	}

	if(peer && peer->getIdentity().noChat())
		return;

	const auto sender = echo ? cm->getMe() : user;
	Identity offlineSender(sender, 0);
	if(!peer) {
		offlineSender.setNick(echo ? mentionNick : cm->getNick(getHintedUser()));
		if(echo) offlineSender.setSelf();
	}
	fire(UserConnectionListener::PrivateMessage(), this, ChatMessage(message, peer ? peer->getIdentity() : offlineSender,
		echo ? user : cm->getMe(), sender, thirdPerson, timestamp, richText, mentionNick, peer));
}

void UserConnection::on(Connected) noexcept {
	setLastActivity(GET_TICK());
	fire(UserConnectionListener::Connected(), this);
}

void UserConnection::on(Data, uint8_t* data, size_t len) noexcept {
	setLastActivity(GET_TICK());
	fire(UserConnectionListener::Data(), this, data, len);
}

void UserConnection::on(BytesSent, size_t bytes, size_t actual) noexcept {
	setLastActivity(GET_TICK());
	fire(UserConnectionListener::BytesSent(), this, bytes, actual);
}

void UserConnection::on(ModeChange) noexcept {
	setLastActivity(GET_TICK());
	fire(UserConnectionListener::ModeChange(), this);
}

void UserConnection::on(TransmitDone) noexcept {
	fire(UserConnectionListener::TransmitDone(), this);
}

void UserConnection::on(Failed, const string& aLine) noexcept {
	setState(STATE_UNCONNECTED);
	fire(UserConnectionListener::Failed(), this, aLine);

	delete this;
}

// # ms we should aim for per segment
static const int64_t SEGMENT_TIME = 120*1000;
static const int64_t MIN_CHUNK_SIZE = 512*1024;

void UserConnection::updateChunkSize(int64_t leafSize, int64_t lastChunk, uint64_t ticks) {
	if(chunkSize == 0) {
		chunkSize = std::max(MIN_CHUNK_SIZE, std::min(lastChunk, static_cast<int64_t>(1024*1024)));
		return;
	}

	if(ticks <= 10) {
		// Can't rely on such fast transfers - double
		chunkSize *= 2;
		return;
	}

	double lastSpeed = (1000. * lastChunk) / ticks;

	auto targetSize = chunkSize;

	// How long current chunk size would take with the last speed...
	double msecs = 1000 * targetSize / lastSpeed;

	if(msecs < SEGMENT_TIME / 4) {
		targetSize *= 2;
	} else if(msecs < SEGMENT_TIME / 1.25) {
		targetSize += leafSize;
	} else if(msecs < SEGMENT_TIME * 1.25) {
		// We're close to our target size - don't change it
	} else if(msecs < SEGMENT_TIME * 4) {
		targetSize = std::max(MIN_CHUNK_SIZE, targetSize - chunkSize);
	} else {
		targetSize = std::max(MIN_CHUNK_SIZE, targetSize / 2);
	}

	chunkSize = targetSize;
}

void UserConnection::send(const string& aString) {
	// Capability-bearing records have a single path which bypasses raw hooks.
	if(aString.compare(0, 4, "CPFT") == 0)
		return;
	if(auto* plugins = PluginManager::getInstance(); plugins->wants(DCAPI2_EV_NET_PEER_OUT)) {
		const auto verdict = plugins->peerLine(*this, true, aString.data(), aString.size());
		if(verdict.consumed())
			return;
		if(verdict.replaced()) {
			setLastActivity(GET_TICK());
			socket->write(verdict.data);
			return;
		}
	}

	setLastActivity(GET_TICK());
	socket->write(aString);
}

} // namespace dcpp
