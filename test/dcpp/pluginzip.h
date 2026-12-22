// Copyright (C) 2026 iceman50. GPL-3.0-or-later.
#ifndef DCPP_TEST_PLUGIN_ZIP_H
#define DCPP_TEST_PLUGIN_ZIP_H

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <zlib.h>

#include <dcpp/core/io/File.h>

namespace dcpp {

/** A small writer of stored (uncompressed) ZIP files: the hostile and the ordinary packages of the tests are
built byte by byte, so the tests do not depend on any packing tool. `attributes` are the external attributes of
every entry (a symbolic link is 0120777 << 16). Returns the path it wrote. */
inline std::string writeTestZip(const std::string& path, const std::vector<std::pair<std::string, std::string>>& files,
	uint32_t attributes = 0)
{
	std::string bytes, central;
	auto number = [](std::string& out, uint32_t value, unsigned width) {
		for(unsigned i = 0; i < width; ++i) out += static_cast<char>(value >> (8 * i));
	};
	for(const auto& file: files) {
		const auto offset = static_cast<uint32_t>(bytes.size());
		const auto crc = crc32(0, reinterpret_cast<const Bytef*>(file.second.data()), static_cast<uInt>(file.second.size()));
		number(bytes, 0x04034b50, 4); number(bytes, 20, 2);
		for(unsigned i = 0; i < 4; ++i) number(bytes, 0, 2); // flags, method, time, date
		number(bytes, crc, 4); number(bytes, static_cast<uint32_t>(file.second.size()), 4);
		number(bytes, static_cast<uint32_t>(file.second.size()), 4);
		number(bytes, static_cast<uint32_t>(file.first.size()), 2); number(bytes, 0, 2);
		bytes += file.first; bytes += file.second;
		number(central, 0x02014b50, 4); number(central, 0x0314, 2); number(central, 20, 2);
		for(unsigned i = 0; i < 4; ++i) number(central, 0, 2);
		number(central, crc, 4); number(central, static_cast<uint32_t>(file.second.size()), 4);
		number(central, static_cast<uint32_t>(file.second.size()), 4);
		number(central, static_cast<uint32_t>(file.first.size()), 2);
		for(unsigned i = 0; i < 4; ++i) number(central, 0, 2); // extra, comment, disk, internal attributes
		number(central, attributes, 4); number(central, offset, 4); central += file.first;
	}
	const auto offset = static_cast<uint32_t>(bytes.size());
	bytes += central;
	number(bytes, 0x06054b50, 4); number(bytes, 0, 2); number(bytes, 0, 2);
	number(bytes, static_cast<uint32_t>(files.size()), 2); number(bytes, static_cast<uint32_t>(files.size()), 2);
	number(bytes, static_cast<uint32_t>(central.size()), 4); number(bytes, offset, 4); number(bytes, 0, 2);
	File(path, File::WRITE, File::CREATE | File::TRUNCATE).write(bytes);
	return path;
}

} // namespace dcpp

#endif
