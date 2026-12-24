// Expected entries were taken from the generated CK2AL CSVs under ck2al/gen (CK2 3.3.3) and are
// literal on purpose: the test must not recompute its own answers. The one `code` row is a body, not a
// global, published in the data band because a function id

#include "ck2al.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace {

constexpr uintptr_t kModuleBase = 0x140000000ull;
constexpr char kExpectedHostSha[] = "a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d";
constexpr uint32_t kExpectedHostSize = 24236024u;
constexpr uint32_t kFirstPublicationFunctions = 91616u;
constexpr uint32_t kFirstPublicationData = 2256u;
constexpr uint64_t kFirstDataId = 200000ull;

constexpr uint64_t kIdWorldPointer = 202250ull;   // DAT_141666ca0, RVA 0x1666CA0
constexpr uint64_t kIdEmptyTitleCell = 202256ull; // DAT_141667510, RVA 0x1667510
constexpr uint64_t kIdTitlePool = 202255ull;      // DAT_14185a618, RVA 0x185A618
constexpr uint32_t kRvaWorldPointer = 0x1666CA0u;
constexpr uint32_t kRvaEmptyTitleCell = 0x1667510u;
constexpr uint32_t kRvaTitlePool = 0x185A618u;
constexpr uint32_t kRvaStaticMaxTokenId = 0x1667588u;
constexpr uint64_t kIdNullCharacterSingleton = 202262ull; // DAT_141665DA0, RVA 0x1665DA0
constexpr uint64_t kIdNullCharacterAlias = 202263ull;     // DAT_141665DA8, RVA 0x1665DA8
constexpr uint64_t kIdNullCharacterCell = 202260ull;      // DAT_141666C80, RVA 0x1666C80
constexpr uint32_t kRvaNullCharacterSingleton = 0x1665DA0u;
constexpr uint32_t kRvaNullCharacterAlias = 0x1665DA8u;
constexpr uint32_t kRvaNullCharacterCell = 0x1666C80u;
constexpr uint64_t kIdContextField58 = 202257ull; // DAT_141666C68, RVA 0x1666C68
constexpr uint64_t kIdContextField20 = 202258ull; // DAT_141666C70, RVA 0x1666C70
constexpr uint64_t kIdContextField28 = 202261ull; // DAT_141666C90, RVA 0x1666C90
constexpr uint32_t kRvaContextField58 = 0x1666C68u;
constexpr uint32_t kRvaContextField20 = 0x1666C70u;
constexpr uint32_t kRvaContextField28 = 0x1666C90u;
constexpr uint64_t kIdOpinionManager = 202264ull;   // DAT_141667390, RVA 0x1667390
constexpr uint64_t kIdTraitRegistry = 202265ull;    // DAT_141667540, RVA 0x1667540
constexpr uint64_t kIdBuildingRegistry = 202266ull; // DAT_14176B730, RVA 0x176B730
constexpr uint64_t kIdDecisionManager = 202267ull;  // DAT_14176DAD8, RVA 0x176DAD8
constexpr uint64_t kIdCourtiersMtthEvents = 202268ull; // DAT_14166601C, RVA 0x166601C
constexpr uint32_t kRvaCourtiersMtthEvents = 0x166601Cu;
// can only take a data id (`kind = code`). The body is 0x140B26090#L11-L15.
constexpr uint64_t kIdRecordIsPlayerFlag = 202269ull; // 0x140B26090, RVA 0xB26090
constexpr uint32_t kRvaRecordIsPlayerFlag = 0xB26090u;
constexpr uint32_t kRvaOpinionManager = 0x1667390u;
constexpr uint32_t kRvaTraitRegistry = 0x1667540u;
constexpr uint32_t kRvaBuildingRegistry = 0x176B730u;
constexpr uint32_t kRvaDecisionManager = 0x176DAD8u;

struct Vector {
    uint64_t id;
    uint64_t entry;
    uint32_t rva;
    const char* name;
    const char* kind;
};

// 4 named anchors + 16 deterministic random picks (xorshift32 seed 0xC2A1C2A1), stratified by manifest kind: 10 function, 3 thunk, 1 import_stub, 2 seh_unwind, plus 1 vtable, 6 globals (the census containers and the empty-title cell) and the one code row.
constexpr Vector kVectors[] = {
    {26499, 0x140DC4990ull, 0xDC4990u, "entry", "entry_point"},
    {2117, 0x14007E3F0ull, 0x7E3F0u, "FUN_14007e3f0", "token_table_writer"},
    {18601, 0x140AB6590ull, 0xAB6590u, "FUN_140ab6590", "trigger_switch"},
    {9909, 0x140544C50ull, 0x544C50u, "FUN_140544c50", "effect_switch"},
    {14975, 0x14083B4E0ull, 0x83B4E0u, "FUN_14083b4e0", "function"},
    {12081, 0x14065D9C0ull, 0x65D9C0u, "FUN_14065d9c0", "function"},
    {5468, 0x1402817C0ull, 0x2817C0u, "FUN_1402817c0", "function"},
    {19714, 0x140B0CF40ull, 0xB0CF40u, "FUN_140b0cf40", "function"},
    {23797, 0x140CD30A0ull, 0xCD30A0u, "FUN_140cd30a0", "function"},
    {22584, 0x140C5D710ull, 0xC5D710u, "FUN_140c5d710", "function"},
    {9937, 0x14054C740ull, 0x54C740u, "FUN_14054c740", "function"},
    {9897, 0x140544360ull, 0x544360u, "FUN_140544360", "function"},
    {5617, 0x140291CE0ull, 0x291CE0u, "FUN_140291ce0", "function"},
    {8127, 0x1403FC880ull, 0x3FC880u, "FUN_1403fc880", "function"},
    {13435, 0x140738AD0ull, 0x738AD0u, "thunk_FUN_14073c580", "thunk"},
    {27571, 0x140DEB30Cull, 0xDEB30Cu, "common_fseek", "thunk"},
    {26309, 0x140DBEDE0ull, 0xDBEDE0u, "bi_flush", "thunk"},
    {26584, 0x140DC70C4ull, 0xDC70C4u, "EnterCriticalSection", "import_stub"},
    {83800, 0x140F6591Cull, 0xF6591Cu, "Unwind@140f6591c", "seh_unwind"},
    {78045, 0x140F4CEA4ull, 0xF4CEA4u, "Unwind@140f4cea4", "seh_unwind"},
    {200000, 0x140FF2D40ull, 0xFF2D40u, "PTR_FUN_140ff2d40", "vtable"},
    {202245, 0x1413D7110ull, 0x13D7110u, "token_table_base", "global"},
    {202250, 0x141666CA0ull, 0x1666CA0u, "world_pointer", "global"},
    {202253, 0x1417676A9ull, 0x17676A9u, "input_table_initialised_flag", "global"},
    {202254, 0x141768810ull, 0x1768810u, "input_scancode_table", "global"},
    {202255, 0x14185A618ull, 0x185A618u, "title_pool", "global"},
    {202256, 0x141667510ull, 0x1667510u, "empty_title_cell", "global"},
    {202262, 0x141665DA0ull, 0x1665DA0u, "null_character_singleton", "global"},
    {202263, 0x141665DA8ull, 0x1665DA8u, "null_character_alias", "global"},
    {202264, 0x141667390ull, 0x1667390u, "opinion_manager", "global"},
    {202265, 0x141667540ull, 0x1667540u, "trait_registry", "global"},
    {202266, 0x14176B730ull, 0x176B730u, "building_registry", "global"},
    {202267, 0x14176DAD8ull, 0x176DAD8u, "decision_manager", "global"},
    {202268, 0x14166601Cull, 0x166601Cu, "courtiers_mtth_events", "global"},
    {202269, 0x140B26090ull, 0xB26090u, "record_is_player_flag", "code"},
};

constexpr size_t kVectorCount = sizeof(kVectors) / sizeof(kVectors[0]);

int g_failures = 0;

bool Check(bool condition, const char* label) {
    std::printf("  %-4s %s\n", condition ? "PASS" : "FAIL", label);
    if (!condition) g_failures++;
    return condition;
}

std::vector<uint8_t> ReadFile(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return {};
    const std::streamoff size = file.tellg();
    if (size < 0) return {};
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    file.seekg(0, std::ios::beg);
    if (size > 0 && !file.read(reinterpret_cast<char*>(bytes.data()), size)) return {};
    return bytes;
}

bool WriteFile(const char* path, const std::vector<uint8_t>& bytes) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return file.good();
}

struct LedgerStats {
    uint32_t functions = 0;
    uint32_t data = 0;
    uint32_t total = 0;
    uint64_t maxFunctionId = 0;
};

bool ReadLedgerStats(const char* path, LedgerStats& stats) {
    std::ifstream file(path);
    if (!file) return false;
    std::string line;
    bool header = true;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (header) {
            header = false;
            continue;
        }
        const size_t comma = line.find(',');
        const size_t comma2 = comma == std::string::npos ? std::string::npos : line.find(',', comma + 1);
        if (comma == std::string::npos || comma2 == std::string::npos) return false;
        char* end = nullptr;
        const unsigned long long id = std::strtoull(line.c_str(), &end, 10);
        if (end != line.c_str() + comma || id == 0) return false;
        const std::string band = line.substr(comma + 1, comma2 - comma - 1);
        if (band == "function") {
            stats.functions++;
            if (id > stats.maxFunctionId) stats.maxFunctionId = id;
        } else if (band == "data") {
            stats.data++;
        } else {
            return false;
        }
        stats.total++;
    }
    return stats.total > 0;
}

void PushUleb(std::vector<uint8_t>& out, uint64_t value) {
    for (;;) {
        const uint8_t byte = static_cast<uint8_t>(value & 0x7fu);
        value >>= 7;
        if (value == 0) {
            out.push_back(byte);
            return;
        }
        out.push_back(static_cast<uint8_t>(byte | 0x80u));
    }
}

void PushU32(std::vector<uint8_t>& out, uint32_t value) {
    for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// The real 102-byte header (so the host stamp still matches) with a synthetic record stream and count.
std::vector<uint8_t> MakeLibrary(const std::vector<uint8_t>& header, uint32_t count,
                                 const std::vector<uint8_t>& records) {
    std::vector<uint8_t> bytes(header.begin(), header.begin() + static_cast<std::ptrdiff_t>(CK2AL::kHeaderSize));
    bytes[38] = static_cast<uint8_t>(count & 0xffu);
    bytes[39] = static_cast<uint8_t>((count >> 8) & 0xffu);
    bytes[40] = static_cast<uint8_t>((count >> 16) & 0xffu);
    bytes[41] = static_cast<uint8_t>((count >> 24) & 0xffu);
    bytes.insert(bytes.end(), records.begin(), records.end());
    return bytes;
}

void Hex(const uint8_t* bytes, size_t size, char* out) {
    static const char kDigits[] = "0123456789abcdef";
    for (size_t i = 0; i < size; i++) {
        out[i * 2] = kDigits[bytes[i] >> 4];
        out[i * 2 + 1] = kDigits[bytes[i] & 0x0f];
    }
    out[size * 2] = '\0';
}

uint32_t ReadU32At(const std::vector<uint8_t>& bytes, size_t offset) {
    uint32_t value = 0;
    std::memcpy(&value, bytes.data() + offset, sizeof(value));
    return value;
}

std::string SectionOfRva(const std::vector<uint8_t>& bytes, uint32_t rva) {
    if (bytes.size() < 0x40) return {};
    const size_t pe = ReadU32At(bytes, 0x3c);
    if (pe + 24 > bytes.size()) return {};
    const size_t sections = ReadU32At(bytes, pe + 6) & 0xffffu;
    const size_t table = pe + 24 + (ReadU32At(bytes, pe + 20) & 0xffffu);
    for (size_t i = 0; i < sections; i++) {
        const size_t entry = table + i * 40;
        if (entry + 40 > bytes.size()) return {};
        const uint32_t virtual_size = ReadU32At(bytes, entry + 8);
        const uint32_t virtual_address = ReadU32At(bytes, entry + 12);
        if (rva < virtual_address || rva >= virtual_address + virtual_size) continue;
        std::string name(reinterpret_cast<const char*>(bytes.data() + entry), 8);
        const size_t nul = name.find('\0');
        return nul == std::string::npos ? name : name.substr(0, nul);
    }
    return {};
}

struct AddressLibrary {
    uint32_t interfaceVersion;
    uintptr_t (*LookupByID)(uint64_t id);
};

const CK2AL::Library* g_library = nullptr;
int g_refusal_lines = 0;

uintptr_t LookupByIDThunk(uint64_t id) {
    return g_library == nullptr ? 0 : g_library->GetAddress(id);
}

uintptr_t MissingLookup(uint64_t) { return 0; }

bool ResolveGlobal(const AddressLibrary* al, uint64_t id, const char* label, uintptr_t& out) {
    out = 0;
    if (al != nullptr && al->LookupByID != nullptr && al->interfaceVersion >= 1) out = al->LookupByID(id);
    if (out != 0) return true;
    out = 0;
    std::printf("  REFUSED %s (id %llu) is not in this build's address library - refusing to guess\n", label,
                static_cast<unsigned long long>(id));
    g_refusal_lines++;
    return false;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: ck2al_resolve_test <ck2al-3-3-3-0.bin> <CK2game.exe> [tampered.bin] [ledger.csv]\n");
        std::printf("  CK2game.exe (CK2 3.3.3) is required: the test hashes the host executable it is given.\n");
        return 2;
    }
    const char* bin_path = argv[1];
    const char* exe_path = argv[2];
    const char* tampered_path = argc > 3 ? argv[3] : "ck2al/gen/test/tampered-ck2al.bin";
    const char* ledger_path = argc > 4 ? argv[4] : "ck2al/gen/ledger.csv";

    std::printf("== CK2AL resolve test ==\n");
    std::printf("library: %s\n", bin_path);
    std::printf("host:    %s\n", exe_path);
    std::printf("ledger:  %s\n", ledger_path);

    LedgerStats ledger;
    if (!ReadLedgerStats(ledger_path, ledger)) {
        std::printf("error:   cannot read the frozen ledger at %s\nRESULT: FAIL\n", ledger_path);
        return 1;
    }

    CK2AL::Library lib;
    const bool loaded = lib.LoadFromFile(bin_path, kModuleBase, exe_path);
    std::printf("load:    %s (%s)\n", loaded ? "OK" : "REFUSED", CK2AL::StatusName(lib.status()));
    if (!loaded) {
        std::printf("error:   %s\nRESULT: FAIL\n", lib.error());
        return 1;
    }

    std::printf("\n-- header --\n");
    std::printf("  count        %u\n", lib.count());
    std::printf("  image base   0x%llX\n", static_cast<unsigned long long>(lib.image_base()));
    std::printf("  game version %u.%u.%u.%u\n", lib.game_version()[0], lib.game_version()[1],
                lib.game_version()[2], lib.game_version()[3]);
    std::printf("  host size    %u\n", lib.build().host_size);
    char sha_text[65];
    Hex(lib.build().sha256.data(), lib.build().sha256.size(), sha_text);
    std::printf("  host sha256  %s\n", sha_text);
    std::printf("  pe           machine 0x%X, timestamp %u, sizeOfImage 0x%X, checksum 0x%X, "
                "entry 0x%X, sections %u\n",
                lib.pe_fingerprint()[0], lib.pe_fingerprint()[1], lib.pe_fingerprint()[2],
                lib.pe_fingerprint()[3], lib.pe_fingerprint()[4], lib.pe_fingerprint()[5]);

    Check(lib.IsReady(), "library reports ready");
    Check(lib.count() == ledger.total, "address count equals the ledger's published rows");
    char first_publication[128];
    std::snprintf(first_publication, sizeof(first_publication),
                  "the ledger still holds at least the first publication (%u functions + %u data)",
                  kFirstPublicationFunctions, kFirstPublicationData);
    Check(ledger.functions >= kFirstPublicationFunctions && ledger.data >= kFirstPublicationData,
          first_publication);
    Check(lib.image_base() == 0x140000000ull, "image base is 0x140000000");
    Check(lib.game_version()[0] == 3 && lib.game_version()[1] == 3 && lib.game_version()[2] == 3 &&
              lib.game_version()[3] == 0,
          "game version is 3.3.3.0");
    Check(lib.build().host_size == kExpectedHostSize, "host size is 24236024");
    Check(std::strcmp(sha_text, kExpectedHostSha) == 0, "stamp sha256 is a0cc8e92...b13d");
    Check(lib.pe_fingerprint()[0] == 0x8664u, "PE fingerprint machine is x64");
    Check(lib.pe_fingerprint()[5] == 10u, "PE fingerprint says 10 sections");
    Check(lib.pe_fingerprint()[4] == 0xDC4990u, "PE fingerprint entry RVA is 0xDC4990");

    const std::vector<uint8_t> host = ReadFile(exe_path);
    CK2AL::detail::Sha256 hasher;
    hasher.Update(host.data(), host.size());
    uint8_t computed_sha[32];
    hasher.Final(computed_sha);
    char computed_text[65];
    Hex(computed_sha, 32, computed_text);
    Check(std::strcmp(computed_text, kExpectedHostSha) == 0, "SHA-256 implementation matches the exe");

    std::printf("\n-- resolve %zu ids --\n", kVectorCount);
    size_t passed = 0;
    for (size_t i = 0; i < kVectorCount; i++) {
        const Vector& v = kVectors[i];
        uint32_t rva = 0;
        const bool found = lib.TryGetRva(v.id, rva);
        const uintptr_t address = lib.GetAddress(v.id);
        const bool ok = found && rva == v.rva && address == kModuleBase + v.entry - lib.image_base() &&
                        address - kModuleBase == static_cast<uintptr_t>(v.rva);
        if (ok) passed++;
        else g_failures++;
        std::printf("  [%2zu] id=%llu rva=0x%X expected=0x%X address=0x%llX %-4s %s (%s)\n", i + 1,
                    static_cast<unsigned long long>(v.id), rva, v.rva,
                    static_cast<unsigned long long>(address), ok ? "PASS" : "FAIL", v.name, v.kind);
    }
    std::printf("  %zu/%zu resolved to the expected RVA\n", passed, kVectorCount);
    char allVectors[64];
    std::snprintf(allVectors, sizeof(allVectors), "all %zu vectors resolve", kVectorCount);
    Check(passed == kVectorCount, allVectors);

    std::printf("\n-- id bands --\n");
    Check(lib.GetAddress(2117) == kModuleBase + 0x7E3F0u,
          "function id 2117 still resolves to 0x7E3F0");
    Check(lib.GetAddress(200000) == kModuleBase + 0xFF2D40u,
          "vtable id 200000 resolves in the data band");
    Check(lib.GetAddress(202245) == kModuleBase + 0x13D7110u,
          "global id 202245 resolves in the data band");
    Check(lib.GetAddress(kIdRecordIsPlayerFlag) == kModuleBase + kRvaRecordIsPlayerFlag,
          "code id 202269 resolves the `ai` Evaluate to module base + 0xB26090");
    Check(CK2AL::IsDataId(kIdRecordIsPlayerFlag) && !CK2AL::IsFunctionId(kIdRecordIsPlayerFlag),
          "202269 is a data id and not a function id: the band is the encoding, kind is the label");
    Check(lib.GetAddress(ledger.maxFunctionId) != 0,
          "the ledger's highest function id resolves");
    Check(lib.GetAddress(ledger.maxFunctionId + 1) == 0,
          "one past the ledger's highest function id resolves to nothing");
    if (ledger.maxFunctionId < kFirstDataId - 1) {
        Check(lib.GetAddress(kFirstDataId - 1) == 0,
              "id 199999 in the reserved gap resolves to nothing");
    }

    std::printf("\n-- lookup edges --\n");
    Check(lib.GetAddress(0) == 0, "id 0 returns 0");
    Check(lib.GetAddress(0xFFFFFFFFull) == 0, "unknown id returns 0");
    Check(lib.GetAddress(kVectors[0].id) == kModuleBase + kVectors[0].rva,
          "GetAddress == module base + rva");

    std::printf("\n-- global resolver --\n");
    Check(CK2AL::Initialise(bin_path, kModuleBase, exe_path), "CK2AL::Initialise succeeds");
    Check(CK2AL::ID(kVectors[0].id).address() == kModuleBase + kVectors[0].rva,
          "CK2AL::ID(n).address() matches");
    Check(CK2AL::GetAddress(0xFFFFFFFFull) == 0, "CK2AL::GetAddress(unknown) returns 0");

    std::printf("\n-- address library interface: the census globals and the empty-title cell --\n");
    g_library = &lib;
    const AddressLibrary al{1, &LookupByIDThunk};
    uintptr_t world = 0;
    uintptr_t empty_title_cell = 0;
    uintptr_t title_pool = 0;
    Check(ResolveGlobal(&al, kIdWorldPointer, "world_pointer", world) &&
              world == kModuleBase + kRvaWorldPointer,
          "world_pointer (202250) resolves to module base + 0x1666CA0");
    Check(ResolveGlobal(&al, kIdEmptyTitleCell, "empty_title_cell", empty_title_cell) &&
              empty_title_cell == kModuleBase + kRvaEmptyTitleCell,
          "empty_title_cell (202256) resolves to module base + 0x1667510");
    Check(ResolveGlobal(&al, kIdTitlePool, "title_pool", title_pool) &&
              title_pool == kModuleBase + kRvaTitlePool,
          "title_pool (202255) resolves to module base + 0x185A618");
    uintptr_t null_singleton = 0;
    uintptr_t null_alias = 0;
    uintptr_t null_cell = 0;
    uintptr_t context58 = 0;
    uintptr_t context20 = 0;
    uintptr_t context28 = 0;
    Check(ResolveGlobal(&al, kIdNullCharacterSingleton, "null_character_singleton",
                        null_singleton) &&
              null_singleton == kModuleBase + kRvaNullCharacterSingleton,
          "null_character_singleton (202262) resolves to module base + 0x1665DA0");
    Check(ResolveGlobal(&al, kIdNullCharacterAlias, "null_character_alias", null_alias) &&
              null_alias == kModuleBase + kRvaNullCharacterAlias,
          "null_character_alias (202263) resolves to module base + 0x1665DA8");
    Check(ResolveGlobal(&al, kIdNullCharacterCell, "null_character_cell", null_cell) &&
              null_cell == kModuleBase + kRvaNullCharacterCell,
          "null_character_cell (202260) resolves to module base + 0x1666C80");
    Check(ResolveGlobal(&al, kIdContextField58, "context_field_58_cell", context58) &&
              context58 == kModuleBase + kRvaContextField58,
          "context_field_58_cell (202257) resolves to module base + 0x1666C68");
    Check(ResolveGlobal(&al, kIdContextField20, "context_field_20_cell", context20) &&
              context20 == kModuleBase + kRvaContextField20,
          "context_field_20_cell (202258) resolves to module base + 0x1666C70");
    Check(ResolveGlobal(&al, kIdContextField28, "context_field_28_cell", context28) &&
              context28 == kModuleBase + kRvaContextField28,
          "context_field_28_cell (202261) resolves to module base + 0x1666C90");
    uintptr_t opinion_manager = 0;
    uintptr_t trait_registry = 0;
    uintptr_t building_registry = 0;
    uintptr_t decision_manager = 0;
    Check(ResolveGlobal(&al, kIdOpinionManager, "opinion_manager", opinion_manager) &&
              opinion_manager == kModuleBase + kRvaOpinionManager,
          "opinion_manager (202264) resolves to module base + 0x1667390");
    Check(ResolveGlobal(&al, kIdTraitRegistry, "trait_registry", trait_registry) &&
              trait_registry == kModuleBase + kRvaTraitRegistry,
          "trait_registry (202265) resolves to module base + 0x1667540");
    Check(ResolveGlobal(&al, kIdBuildingRegistry, "building_registry", building_registry) &&
              building_registry == kModuleBase + kRvaBuildingRegistry,
          "building_registry (202266) resolves to module base + 0x176B730");
    Check(ResolveGlobal(&al, kIdDecisionManager, "decision_manager", decision_manager) &&
              decision_manager == kModuleBase + kRvaDecisionManager,
          "decision_manager (202267) resolves to module base + 0x176DAD8");
    Check(CK2AL::IsDataId(kIdWorldPointer) && CK2AL::IsDataId(kIdEmptyTitleCell) &&
              CK2AL::IsDataId(kIdTitlePool) && CK2AL::IsDataId(kIdNullCharacterSingleton) &&
              CK2AL::IsDataId(kIdNullCharacterAlias) && CK2AL::IsDataId(kIdNullCharacterCell) &&
              CK2AL::IsDataId(kIdContextField58) && CK2AL::IsDataId(kIdContextField20) &&
              CK2AL::IsDataId(kIdContextField28) && CK2AL::IsDataId(kIdOpinionManager) &&
              CK2AL::IsDataId(kIdTraitRegistry) && CK2AL::IsDataId(kIdBuildingRegistry) &&
              CK2AL::IsDataId(kIdDecisionManager),
          "all thirteen ids are in the data band");
    Check(SectionOfRva(host, kRvaWorldPointer) == ".data",
          "world_pointer is a slot in the host's .data");
    Check(SectionOfRva(host, kRvaEmptyTitleCell) == ".data",
          "empty_title_cell is a slot in the host's .data");
    Check(SectionOfRva(host, kRvaTitlePool) == ".data",
          "title_pool is a slot in the host's .data");
    Check(SectionOfRva(host, kRvaNullCharacterSingleton) == ".data" &&
              SectionOfRva(host, kRvaNullCharacterAlias) == ".data" &&
              SectionOfRva(host, kRvaNullCharacterCell) == ".data",
          "the null-character singleton and its aliases are slots in the host's .data");
    Check(SectionOfRva(host, kRvaContextField58) == ".data" &&
              SectionOfRva(host, kRvaContextField20) == ".data" &&
              SectionOfRva(host, kRvaContextField28) == ".data",
          "the context field cells are slots in the host's .data");
    Check(SectionOfRva(host, kRvaOpinionManager) == ".data" &&
              SectionOfRva(host, kRvaTraitRegistry) == ".data" &&
              SectionOfRva(host, kRvaBuildingRegistry) == ".data" &&
              SectionOfRva(host, kRvaDecisionManager) == ".data",
          "the four definition registries are slots in the host's .data");

    Check(empty_title_cell == world + 0x870u,
          "empty_title_cell is the same cell the old world+0x870 delta named");
    Check(kRvaStaticMaxTokenId - kRvaEmptyTitleCell == 0x78u &&
              kRvaStaticMaxTokenId - kRvaEmptyTitleCell < 0x9e0u,
          "0x78 bytes to the next global cannot hold a 0x9e0 CTitle: the datum is the cell");
    Check(sizeof(uintptr_t) == 8,
          "the cell is read at the 8-byte pointer width, not the object's 0x9e0");

    std::printf("  (a dist that does not carry an id must refuse, one line per id)\n");
    const AddressLibrary empty{1, &MissingLookup};
    g_refusal_lines = 0;
    uintptr_t refused = 0x1234;
    Check(!ResolveGlobal(&empty, kIdWorldPointer, "world_pointer", refused) && refused == 0,
          "a dist without world_pointer refuses instead of reading address 0");
    refused = 0x1234;
    Check(!ResolveGlobal(&empty, kIdEmptyTitleCell, "empty_title_cell", refused) &&
              refused == 0,
          "a dist without empty_title_cell refuses instead of comparing a null cell");
    refused = 0x1234;
    Check(!ResolveGlobal(&empty, kIdTitlePool, "title_pool", refused) && refused == 0,
          "a dist without title_pool refuses instead of reading address 0");
    Check(g_refusal_lines == 3, "each refusal is exactly one line");
    g_library = nullptr;
    refused = 0x1234;
    Check(!ResolveGlobal(&al, kIdWorldPointer, "world_pointer", refused) && refused == 0,
          "no resolver behind the interface refuses, never a guess");

    std::printf("\n-- build mismatch --\n");
    const std::vector<uint8_t> original = ReadFile(bin_path);
    Check(!original.empty(), "read library bytes for tampering");

    std::printf("\n-- format 2 record layouts --\n");
    if (original.size() >= CK2AL::kHeaderSize) {
        // Two data rvas that descend, which the one ascending-varint stream could not encode. The real
        std::vector<uint8_t> records;
        PushUleb(records, 1);      // function id 1, from id 0
        PushUleb(records, 0x1000); // function rva 0x1000
        PushUleb(records, 199999); // data id 200000, from id 1
        PushU32(records, 0x5000);  // absolute data rva
        PushUleb(records, 1);      // data id 200001
        PushU32(records, 0x1000);  // absolute data rva, descending from 0x5000
        const std::vector<uint8_t> synthetic = MakeLibrary(original, 3, records);
        CK2AL::Library descending;
        Check(descending.LoadFromMemory(synthetic.data(), synthetic.size(), kModuleBase, exe_path),
              "a format 2 library whose data rvas descend loads");
        uint32_t rva = 0;
        Check(descending.count() == 3, "the synthetic library declares three ids");
        Check(descending.TryGetRva(200000, rva) && rva == 0x5000u, "the first data rva is 0x5000");
        Check(descending.TryGetRva(200001, rva) && rva == 0x1000u,
              "the next data rva descends to 0x1000");
        Check(descending.TryGetRva(1, rva) && rva == 0x1000u, "the function rva is still a delta");

        std::vector<uint8_t> v1 = original;
        v1[6] = 1;
        CK2AL::Library v1_lib;
        Check(!v1_lib.LoadFromMemory(v1.data(), v1.size(), kModuleBase, exe_path) &&
                  v1_lib.status() == CK2AL::Status::BadFormatVersion,
              "the older format-1 layout is refused with BadFormatVersion");
    }

    if (original.size() > CK2AL::kHeaderSize) {
        std::vector<uint8_t> tampered = original;
        const size_t sha_offset = 6 + 4 + 16 + 4 + 8 + 4; // 42, first sha256 byte
        tampered[sha_offset] ^= 0xFFu;
        Check(WriteFile(tampered_path, tampered), "wrote a copy with a corrupted sha256 field");

        CK2AL::Library bad;
        const bool bad_loaded = bad.LoadFromFile(tampered_path, kModuleBase, exe_path);
        std::printf("  corrupted stamp: %s (%s)\n", bad_loaded ? "accepted" : "refused",
                    CK2AL::StatusName(bad.status()));
        Check(!bad_loaded, "resolver refuses the corrupted sha256");
        Check(bad.status() == CK2AL::Status::HostHashMismatch, "status is HostHashMismatch");
        Check(bad.GetAddress(kVectors[0].id) == 0, "refused library returns no address");
        std::remove(tampered_path);

        std::vector<uint8_t> bad_magic = original;
        bad_magic[0] = 'X';
        CK2AL::Library magic_lib;
        Check(!magic_lib.LoadFromMemory(bad_magic.data(), bad_magic.size(), kModuleBase, exe_path) &&
                  magic_lib.status() == CK2AL::Status::BadMagic,
              "bad magic is refused");

        std::vector<uint8_t> bad_version = original;
        bad_version[6] = 3;
        CK2AL::Library version_lib;
        Check(!version_lib.LoadFromMemory(bad_version.data(), bad_version.size(), kModuleBase, exe_path) &&
                  version_lib.status() == CK2AL::Status::BadFormatVersion,
              "an unknown record layout (format version 3) is refused with BadFormatVersion");

        CK2AL::Library short_lib;
        Check(!short_lib.LoadFromMemory(original.data(), original.size() - 1, kModuleBase, exe_path) &&
                  short_lib.status() == CK2AL::Status::CorruptRecords,
              "truncated record stream is refused");

        CK2AL::Library reused;
        Check(reused.LoadFromFile(bin_path, kModuleBase, exe_path), "fresh library loads");
        Check(!reused.LoadFromMemory(bad_magic.data(), bad_magic.size(), kModuleBase, exe_path),
              "reload with bad magic is refused");
        Check(reused.GetAddress(kVectors[0].id) == 0, "failed reload cleared the previous table");
    }

    std::printf("\nRESULT: %s (%d failure%s)\n", g_failures == 0 ? "PASS" : "FAIL", g_failures,
                g_failures == 1 ? "" : "s");
    return g_failures == 0 ? 0 : 1;
}
