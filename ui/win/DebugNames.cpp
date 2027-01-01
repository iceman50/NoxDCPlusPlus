/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "DebugNames.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#include <cxxabi.h>
#include <fcntl.h>
#include <io.h>

#include <dcpp/core/header/w.h>

#include <dwarf.h>
#define LIBDWARF_STATIC
#include <libdwarf.h>

namespace nox {

namespace {

bool readAt(int descriptor, int64_t at, void* data, size_t size) {
	return ::_lseeki64(descriptor, at, SEEK_SET) == at && ::_read(descriptor, data, static_cast<unsigned>(size)) == static_cast<int>(size);
}

/** The header of a program, and where it is in the file; 0 when the file is not one. */
int64_t readHeader(int descriptor, IMAGE_NT_HEADERS64& header) {
	IMAGE_DOS_HEADER dos = {};
	return readAt(descriptor, 0, &dos, sizeof(dos)) && dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0 && readAt(descriptor, dos.e_lfanew, &header, sizeof(header)) &&
		header.Signature == IMAGE_NT_SIGNATURE && header.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC ? dos.e_lfanew : 0;
}

std::string demangled(const std::string& name) {
	int status = 0;
	char* const text = abi::__cxa_demangle(name.c_str(), nullptr, nullptr, &status);
	const std::string result = text && status == 0 ? text : name;
	std::free(text);
	return result;
}

/** The entries of the debug information (DIEs), with what they hold on to. */
class Reader {
public:
	explicit Reader(Dwarf_Debug debug) : debug(debug) { }
	~Reader() {
		if(error) {
			::dwarf_dealloc_error(debug, error);
		}
	}

	/** An entry that is given back when it is not used anymore. */
	class Entry {
	public:
		Entry() = default;
		Entry(Dwarf_Debug debug, Dwarf_Die die) : debug(debug), die(die) { }
		Entry(Entry&& other) noexcept : debug(other.debug), die(std::exchange(other.die, nullptr)) { }
		Entry& operator=(Entry&& other) noexcept {
			std::swap(debug, other.debug);
			std::swap(die, other.die);
			return *this;
		}
		~Entry() {
			if(die) {
				::dwarf_dealloc(debug, die, DW_DLA_DIE);
			}
		}
		explicit operator bool() const { return die; }
		Dwarf_Die get() const { return die; }

	private:
		Dwarf_Debug debug = nullptr;
		Dwarf_Die die = nullptr;
	};

	std::string text(Dwarf_Die die, Dwarf_Half attribute) {
		char* value = nullptr;
		// (The text is not to be given back.)
		return ::dwarf_die_text(die, attribute, &value, &error) == DW_DLV_OK && value ? value : std::string();
	}

	/** The unit of the source that an address is in. */
	Entry unitAt(Dwarf_Addr address) {
		Dwarf_Arange* ranges = nullptr;
		Dwarf_Signed count = 0;
		Dwarf_Die found = nullptr;
		if(::dwarf_get_aranges(debug, &ranges, &count, &error) != DW_DLV_OK) {
			return Entry();
		}
		Dwarf_Arange range = nullptr;
		Dwarf_Off offset = 0;
		if(::dwarf_get_arange(ranges, count, address, &range, &error) != DW_DLV_OK || ::dwarf_get_cu_die_offset(range, &offset, &error) != DW_DLV_OK ||
			::dwarf_offdie_b(debug, offset, 1, &found, &error) != DW_DLV_OK)
		{
			found = nullptr;
		}
		for(Dwarf_Signed i = 0; i < count; ++i) {
			::dwarf_dealloc(debug, ranges[i], DW_DLA_ARANGE);
		}
		::dwarf_dealloc(debug, ranges, DW_DLA_LIST);
		return Entry(debug, found);
	}

	/** The line of the source that is nearest before an address. */
	void line(Dwarf_Die unit, Dwarf_Addr address, DebugNames::Place& place) {
		Dwarf_Unsigned version = 0;
		Dwarf_Small tables = 0;
		Dwarf_Line_Context context = nullptr;
		if(::dwarf_srclines_b(unit, &version, &tables, &context, &error) != DW_DLV_OK) {
			return;
		}
		Dwarf_Line* lines = nullptr;
		Dwarf_Signed count = 0;
		if(::dwarf_srclines_from_linecontext(context, &lines, &count, &error) == DW_DLV_OK) {
			Dwarf_Line best = nullptr;
			Dwarf_Addr nearest = 0;
			for(Dwarf_Signed i = 0; i < count; ++i) {
				Dwarf_Addr start = 0;
				Dwarf_Bool ends = false;
				if(::dwarf_lineendsequence(lines[i], &ends, &error) == DW_DLV_OK && !ends && ::dwarf_lineaddr(lines[i], &start, &error) == DW_DLV_OK
					&& start <= address && (!best || start > nearest))
				{
					best = lines[i];
					nearest = start;
				}
			}
			char* name = nullptr;
			if(best && ::dwarf_linesrc(best, &name, &error) == DW_DLV_OK) {
				place.file = name;
				::dwarf_dealloc(debug, name, DW_DLA_STRING);
				// (A name in the source is told as it is, not as if the source were in the folder that the compiler ran in.)
				auto ranIn = text(unit, DW_AT_comp_dir);
				std::replace(ranIn.begin(), ranIn.end(), '\\', '/');
				if(!ranIn.empty() && place.file.size() > ranIn.size() + 1 && place.file.compare(0, ranIn.size(), ranIn) == 0 && place.file[ranIn.size()] == '/') {
					place.file.erase(0, ranIn.size() + 1);
				}
				Dwarf_Unsigned number = 0;
				if(::dwarf_lineno(best, &number, &error) == DW_DLV_OK) {
					place.line = static_cast<int>(number);
				}
				if(::dwarf_lineoff_b(best, &number, &error) == DW_DLV_OK) {
					place.column = static_cast<int>(number);
				}
			}
		}
		::dwarf_srclines_dealloc_b(context);
	}

	/** The function an address is in: the innermost one, when functions were put into each other. */
	Entry functionAt(Dwarf_Die unit, Dwarf_Addr address) {
		// A unit can have a million entries, most of them for the types of its headers. The function is nearly always where functions
		// usually are; only when it is not, everything is looked through.
		for(const bool everywhere: { false, true }) {
			visited = 0;
			best = { };
			search(unit, address, 1, everywhere);
			if(best.found) {
				break;
			}
		}
		Dwarf_Die die = nullptr;
		if(best.found) {
			::dwarf_offdie_b(debug, best.offset, best.isInfo, &die, &error);
		}
		return Entry(debug, die);
	}

	/** The name of a function, with the names it is in and its parameters where the information has them. */
	std::string nameOf(Dwarf_Die die) {
		std::string name;
		// What the entry is made from says more: the declaration in a class, or the function that was put into another one.
		std::vector<Entry> origins;
		for(auto current = die; current && origins.size() < 16;) {
			for(const auto attribute: { DW_AT_linkage_name, DW_AT_MIPS_linkage_name }) {
				const auto linkage = text(current, static_cast<Dwarf_Half>(attribute));
				if(!linkage.empty()) {
					return demangled(linkage);
				}
			}
			if(name.empty()) {
				name = text(current, DW_AT_name);
			}
			auto next = follow(current, DW_AT_specification);
			if(!next) {
				next = follow(current, DW_AT_abstract_origin);
			}
			origins.push_back(std::move(next));
			current = origins.back().get();
		}
		return name;
	}

private:
	Entry follow(Dwarf_Die die, Dwarf_Half attribute) {
		Dwarf_Die result = nullptr;
		Dwarf_Attribute value = nullptr;
		if(::dwarf_attr(die, attribute, &value, &error) == DW_DLV_OK) {
			Dwarf_Off offset = 0;
			Dwarf_Bool isInfo = true;
			if(::dwarf_global_formref_b(value, &offset, &isInfo, &error) == DW_DLV_OK) {
				::dwarf_offdie_b(debug, offset, isInfo, &result, &error);
			}
			::dwarf_dealloc(debug, value, DW_DLA_ATTR);
		}
		return Entry(debug, result);
	}

	bool contains(Dwarf_Die die, Dwarf_Addr address) {
		Dwarf_Addr low = 0, high = 0;
		Dwarf_Half form = 0;
		enum Dwarf_Form_Class kind = DW_FORM_CLASS_UNKNOWN;
		if(::dwarf_lowpc(die, &low, &error) == DW_DLV_OK && ::dwarf_highpc_b(die, &high, &form, &kind, &error) == DW_DLV_OK) {
			if(kind == DW_FORM_CLASS_CONSTANT) {
				high += low;
			}
			if(address >= low && address < high) {
				return true;
			}
		}

		Dwarf_Attribute ranges = nullptr;
		if(::dwarf_attr(die, DW_AT_ranges, &ranges, &error) != DW_DLV_OK) {
			return false;
		}
		bool found = false;
		Dwarf_Off offset = 0;
		Dwarf_Rnglists_Head head = nullptr;
		Dwarf_Unsigned count = 0;
		if(::dwarf_whatform(ranges, &form, &error) == DW_DLV_OK && ::dwarf_global_formref(ranges, &offset, &error) == DW_DLV_OK &&
			::dwarf_rnglists_get_rle_head(ranges, form, offset, &head, &count, nullptr, &error) == DW_DLV_OK)
		{
			for(Dwarf_Unsigned i = 0; i < count && !found; ++i) {
				unsigned length = 0, type = 0;
				Dwarf_Bool unavailable = false;
				Dwarf_Unsigned start = 0, end = 0;
				found = ::dwarf_get_rnglists_entry_fields_a(head, i, &length, &type, nullptr, nullptr, &unavailable, &start, &end, &error) == DW_DLV_OK &&
					!unavailable && type != DW_RLE_end_of_list && type != DW_RLE_base_address && type != DW_RLE_base_addressx &&
					address >= start && address < end;
			}
			::dwarf_dealloc_rnglists_head(head);
		}
		::dwarf_dealloc(debug, ranges, DW_DLA_ATTR);
		return found;
	}

	void search(Dwarf_Die parent, Dwarf_Addr address, unsigned depth, bool everywhere) {
		// (The limits are for a file that is damaged.)
		constexpr size_t most = 5000000;
		Dwarf_Die first = nullptr;
		if(depth > 128 || visited > most || ::dwarf_child(parent, &first, &error) != DW_DLV_OK) {
			return;
		}
		Entry die(debug, first);
		while(die && visited++ < most) {
			Dwarf_Half tag = 0;
			bool inside = everywhere;
			if(::dwarf_tag(die.get(), &tag, &error) != DW_DLV_OK) {
				tag = 0;
			}
			if(tag == DW_TAG_subprogram || tag == DW_TAG_inlined_subroutine) {
				if((!best.found || depth >= best.depth) && contains(die.get(), address)) {
					Dwarf_Off whole = 0, inUnit = 0;
					if(::dwarf_die_offsets(die.get(), &whole, &inUnit, &error) == DW_DLV_OK) {
						best = { whole, ::dwarf_get_die_infotypes_flag(die.get()), depth, true };
					}
					inside = true;
				}
			} else if(tag == DW_TAG_namespace) {
				inside = true;
			} else if(tag == DW_TAG_lexical_block) {
				inside = inside || contains(die.get(), address);
			}
			if(inside) {
				search(die.get(), address, depth + 1, everywhere);
			}
			Dwarf_Die next = nullptr;
			if(::dwarf_siblingof_c(die.get(), &next, &error) != DW_DLV_OK) {
				break;
			}
			die = Entry(debug, next);
		}
	}

	struct Found {
		Dwarf_Off offset = 0;
		Dwarf_Bool isInfo = true;
		unsigned depth = 0;
		bool found = false;
	};

	Dwarf_Debug debug;
	Dwarf_Error error = nullptr;
	size_t visited = 0;
	Found best;
};

} // unnamed namespace

DebugNames::DebugNames(const std::wstring& path) {
	descriptor = ::_wopen(path.c_str(), _O_RDONLY | _O_BINARY);
	if(descriptor < 0) {
		return;
	}
	IMAGE_NT_HEADERS64 header = {};
	base = readHeader(descriptor, header) ? header.OptionalHeader.ImageBase : 0;
	Dwarf_Error error = nullptr;
	if(!base || ::dwarf_init_b(descriptor, DW_GROUPNUMBER_ANY, nullptr, nullptr, &debug, &error) != DW_DLV_OK) {
		debug = nullptr;
		if(error) {
			::dwarf_dealloc_error(nullptr, error);
		}
	}
}

DebugNames::~DebugNames() {
	if(debug) {
		::dwarf_finish(debug);
	}
	if(descriptor >= 0) {
		::_close(descriptor);
	}
}

DebugNames::Place DebugNames::find(uint64_t offset) const {
	Place place;
	if(!debug) {
		return place;
	}
	place.symbol = symbolAt(offset);
	Reader reader(debug);
	const auto address = base + offset;
	const auto unit = reader.unitAt(address);
	if(!unit) {
		return place;
	}
	reader.line(unit.get(), address, place);
	if(const auto function = reader.functionAt(unit.get(), address)) {
		place.function = reader.nameOf(function.get());
	}
	return place;
}

std::string DebugNames::symbolAt(uint64_t offset) const {
	IMAGE_NT_HEADERS64 header = {};
	const auto at = readHeader(descriptor, header);
	const auto& file = header.FileHeader;
	if(!at || !file.PointerToSymbolTable || !file.NumberOfSymbols) {
		return std::string();
	}
	// The part of the program that the address is in; the symbols count from the start of theirs.
	const auto sections = at + static_cast<int64_t>(offsetof(IMAGE_NT_HEADERS64, OptionalHeader)) + file.SizeOfOptionalHeader;
	SHORT number = 0;
	uint64_t place = 0;
	for(int i = 0; i < file.NumberOfSections && !number; ++i) {
		IMAGE_SECTION_HEADER section = {};
		if(readAt(descriptor, sections + i * static_cast<int64_t>(sizeof(section)), &section, sizeof(section)) && offset >= section.VirtualAddress &&
			offset < uint64_t { section.VirtualAddress } + section.Misc.VirtualSize)
		{
			number = static_cast<SHORT>(i + 1);
			place = offset - section.VirtualAddress;
		}
	}
	if(!number) {
		return std::string();
	}

	// The function that starts nearest before the address.
	constexpr uint32_t blockSize = 8192;
	std::vector<IMAGE_SYMBOL> block(blockSize);
	static_assert(sizeof(IMAGE_SYMBOL) == IMAGE_SIZEOF_SYMBOL);
	IMAGE_SYMBOL best = {};
	bool found = false;
	uint32_t skip = 0;
	for(uint32_t first = 0; first < file.NumberOfSymbols; first += blockSize) {
		const auto count = std::min<uint32_t>(blockSize, file.NumberOfSymbols - first);
		if(!readAt(descriptor, file.PointerToSymbolTable + int64_t { first } * IMAGE_SIZEOF_SYMBOL, block.data(), count * sizeof(IMAGE_SYMBOL))) {
			return std::string();
		}
		for(uint32_t i = 0; i < count; ++i) {
			if(skip) {
				// (What belongs to the symbol before it.)
				--skip;
				continue;
			}
			const auto& symbol = block[i];
			skip = symbol.NumberOfAuxSymbols;
			if(symbol.SectionNumber == number && ISFCN(symbol.Type) && symbol.Value <= place && (!found || symbol.Value > best.Value)) {
				best = symbol;
				found = true;
			}
		}
	}
	if(!found) {
		return std::string();
	}
	if(best.N.Name.Short) {
		const auto* const text = reinterpret_cast<const char*>(best.N.ShortName);
		return demangled(std::string(text, ::strnlen(text, sizeof(best.N.ShortName))));
	}
	// A long name is in the table after the symbols.
	std::vector<char> text(8192);
	const auto names = file.PointerToSymbolTable + int64_t { file.NumberOfSymbols } * IMAGE_SIZEOF_SYMBOL;
	if(::_lseeki64(descriptor, names + best.N.Name.Long, SEEK_SET) < 0) {
		return std::string();
	}
	const auto length = ::_read(descriptor, text.data(), static_cast<unsigned>(text.size()));
	return length > 0 ? demangled(std::string(text.data(), ::strnlen(text.data(), static_cast<size_t>(length)))) : std::string();
}

} // namespace nox
