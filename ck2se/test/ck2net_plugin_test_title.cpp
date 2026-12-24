// The title pool, the census counts and the cp1252 decode.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

void RunTitleTests(HMODULE module, bool (*load)(const Ck2seInterface*)) {
    std::printf("\n[titles: the pool, the census counts, the cp1252 decode]\n");

    auto wired = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_TitleWired"));
    auto get = reinterpret_cast<int (*)(int, void**)>(
        GetProcAddress(module, "Ck2NetTest_TitleGet"));
    auto name = reinterpret_cast<int (*)(void*, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_TitleName"));
    auto idOf = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_TitleId"));
    auto holderOf = reinterpret_cast<void* (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_TitleHolder"));
    Check(wired != nullptr && get != nullptr && name != nullptr && idOf != nullptr &&
              holderOf != nullptr,
          "the title seams are exported");
    if (wired == nullptr || get == nullptr || name == nullptr || idOf == nullptr ||
        holderOf == nullptr)
        return;

    Check(FillTitleFixtures(), "the stand-in title pool is allocated");
    Check(wired() == 1, "the title entries are wired when both cells resolve");

    int unresolved = 0;
    int wrongSlot = 0;
    int wrongId = 0;
    for (std::uint32_t index = 0; index < kStandInTitleCount; ++index) {
        void* title = nullptr;
        if (get(static_cast<int>(index), &title) != 1 || title == nullptr) {
            ++unresolved;
            continue;
        }
        if (title != StandInTitleRecord(index)) ++wrongSlot;
        if (idOf(title) != static_cast<int>(index)) ++wrongId;
    }
    Check(unresolved == 0, "all 7,483 ids resolve to a slot");
    Check(wrongSlot == 0, "each resolves to the slot the block/slot rule names");
    Check(wrongId == 0, "TitleId answers the id each slot resolved by");

    char text[128] = {};
    int named = 0;
    for (std::uint32_t index = 0; index < kStandInTitleNamed; ++index) {
        if (name(StandInTitleRecord(index), text, sizeof(text)) > 0) ++named;
    }
    int noName = 0;
    for (std::uint32_t index = kStandInTitleNamed; index < kStandInTitleCount; ++index) {
        if (name(StandInTitleRecord(index), text, sizeof(text)) == -1) ++noName;
    }
    Check(named == 6475, "6,475 titles come back with a non-empty name");
    Check(noName == 1008, "1,008 come back as null, the empty-title object and a null CTitle");

    void* byEmpty = StandInTitleRecord(kStandInTitleNamed + 1);  // even: the empty object
    void* byNull = StandInTitleRecord(kStandInTitleNamed);       // odd: null CTitle
    Check(name(byEmpty, text, sizeof(text)) == -1 && text[0] == '\0',
          "a record whose CTitle is the empty-title object answers null, not \"\"");
    Check(name(byNull, text, sizeof(text)) == -1 && text[0] == '\0',
          "a record whose CTitle is null answers null");
    Check(idOf(byNull) == static_cast<int>(kStandInTitleNamed),
          "the no-title record is still a pool title with an id");
    Check(idOf(static_cast<void*>(g_emptyTitle)) == -1,
          "the empty-title object itself is not a pool title");

    unsigned char* noIdCtitle = g_titleCtitles + 5 * kStandInCtitleBytes;
    Check(idOf(noIdCtitle) == 5 && name(noIdCtitle, text, sizeof(text)) > 0,
          "a CTitle answers its own id and its name before the id word is cleared");
    std::uint32_t noId = ck2net::kTitleMarkerFree;
    std::memcpy(noIdCtitle + ck2net::kTitleCtitleIdOffset, &noId, sizeof(noId));
    Check(idOf(noIdCtitle) == -1, "a CTitle whose +0x3e0 is 0xffffffff has no id");
    Check(name(noIdCtitle, text, sizeof(text)) > 0,
          "and its name is still read: its class names it, not its id word");
    std::uint32_t idFive = 5;
    std::memcpy(noIdCtitle + ck2net::kTitleCtitleIdOffset, &idFive, sizeof(idFive));

    Check(name(StandInTitleRecord(0), text, sizeof(text)) == 12 &&
              std::strcmp(text, "Mopsouest\xc3\xad" "a") == 0,
          "0xed decodes to i-acute: Mopsouestia's name is the census's UTF-8");
    Check(name(StandInTitleRecord(1), text, sizeof(text)) == 7 &&
              std::strcmp(text, "J\xc3\xbclich") == 0,
          "0xfc decodes to u-umlaut: Julich's name is the census's UTF-8");

    void* countyCtitle = g_titleCtitles + 0 * kStandInCtitleBytes;
    Check(holderOf(StandInTitleRecord(0)) == reinterpret_cast<void*>(kStandInHolderA),
          "a record's holder is its CTitle's +0x498");
    Check(holderOf(countyCtitle) == reinterpret_cast<void*>(kStandInHolderA),
          "a CTitle answers its own holder");
    Check(holderOf(StandInTitleRecord(1)) == reinterpret_cast<void*>(kStandInHolderB) &&
              holderOf(g_titleCtitles + 1 * kStandInCtitleBytes) ==
                  reinterpret_cast<void*>(kStandInHolderB),
          "a second title answers its own, different holder");
    Check(holderOf(StandInTitleRecord(2)) == nullptr,
          "an unheld title answers null, not a guessed character");
    Check(holderOf(byEmpty) == nullptr && holderOf(byNull) == nullptr &&
              holderOf(static_cast<void*>(g_emptyTitle)) == nullptr,
          "a no-title record and the empty-title object have no holder");
    Check(holderOf(nullptr) == nullptr, "a null title has no holder");
    if (FillTitleFixtures() && g_titleCtitles != nullptr) {
        unsigned char* holding = StandInTitleRecord(0);
        alignas(16) void* buildingVector[1] = { g_buildingStandIn };
        void* begin = &buildingVector[0];
        void* end = &buildingVector[1];
        std::memcpy(holding + ck2net::kTitleRecordBuildingBeginOffset, &begin, sizeof(begin));
        std::memcpy(holding + ck2net::kTitleRecordBuildingEndOffset, &end, sizeof(end));

        unsigned char* ctitle = g_titleCtitles;  // title 0's CTitle, whose id word names record 0
        Check(ck2net::CharacterTitleHasBuilding(ctitle, "ca_study") == 1,
              "Title.HasBuilding reads the holding's own vector: ca_study is in it");
        Check(ck2net::CharacterTitleHasBuilding(ctitle, "not_a_building") == 0,
              "a name this registry does not hold answers false");
        Check(ck2net::CharacterTitleHasBuilding(holding, "ca_study") == 1,
              "a pool record resolves to its +0x30 CTitle's id, the same vector");
        void* none = nullptr;
        std::memcpy(holding + ck2net::kTitleRecordBuildingBeginOffset, &none, sizeof(none));
        std::memcpy(holding + ck2net::kTitleRecordBuildingEndOffset, &none, sizeof(none));
        Check(ck2net::CharacterTitleHasBuilding(ctitle, "ca_study") == 0,
              "an empty building vector answers false");
        std::memcpy(holding + ck2net::kTitleRecordBuildingBeginOffset, &begin, sizeof(begin));
        std::memcpy(holding + ck2net::kTitleRecordBuildingEndOffset, &end, sizeof(end));
        Check(ck2net::CharacterTitleHasBuilding(nullptr, "ca_study") == 0,
              "a null title has no building");
        Check(ck2net::CharacterTitleHasBuilding(ctitle, nullptr) == 0,
              "a null name is refused without a call");

        // add_building/remove_building write through the settlement writer (the test's stand-in at
        // id 17276). The write must land on the POOL RECORD - the object HasBuilding reads - not on
        // the CTitle behind it. The fixture carries both objects, so a wrong object fails here.
        auto addBuilding = reinterpret_cast<unsigned char (*)(void*, const char*)>(
            GetProcAddress(module, "Ck2NetTest_TitleAddBuilding"));
        auto removeBuilding = reinterpret_cast<unsigned char (*)(void*, const char*)>(
            GetProcAddress(module, "Ck2NetTest_TitleRemoveBuilding"));
        auto hasBuilding = reinterpret_cast<unsigned char (*)(void*, const char*)>(
            GetProcAddress(module, "Ck2NetTest_TitleHasBuilding"));
        Check(addBuilding != nullptr && removeBuilding != nullptr && hasBuilding != nullptr,
              "the add/remove_building seams are exported");
        if (addBuilding != nullptr && removeBuilding != nullptr && hasBuilding != nullptr) {
            std::int32_t buildingType = 3;
            std::memcpy(reinterpret_cast<unsigned char*>(g_buildingStandIn) + 0x480, &buildingType,
                        sizeof(buildingType));
            std::int32_t titleType = 3;
            std::memcpy(holding + 0x2c, &titleType, sizeof(titleType));

            void* none = nullptr;
            std::memcpy(holding + ck2net::kTitleRecordBuildingBeginOffset, &none, sizeof(none));
            std::memcpy(holding + ck2net::kTitleRecordBuildingEndOffset, &none, sizeof(none));
            Check(addBuilding(ctitle, "ca_study") == 1,
                  "add_building answers 1 for a building whose holding type matches");
            Check(hasBuilding(ctitle, "ca_study") == 1,
                  "and the building reads back through the trigger: the write landed on the pool "
                  "record the reader reads");
            void* ctitleBegin = nullptr;
            std::memcpy(&ctitleBegin, ctitle + ck2net::kTitleRecordBuildingBeginOffset,
                        sizeof(ctitleBegin));
            Check(ctitleBegin == nullptr,
                  "the CTitle's own +0x50 stayed empty: the writer was handed the record, not the "
                  "CTitle");

            titleType = 9;
            std::memcpy(holding + 0x2c, &titleType, sizeof(titleType));
            Check(addBuilding(ctitle, "ca_study") == 0,
                  "the gate reads the record's +0x2c: a building of another holding type is "
                  "refused");
            titleType = 3;
            std::memcpy(holding + 0x2c, &titleType, sizeof(titleType));

            Check(removeBuilding(ctitle, "ca_study") == 1,
                  "remove_building answers 1 and removes it");
            Check(hasBuilding(ctitle, "ca_study") == 0,
                  "the trigger no longer answers it after the remove");
            Check(removeBuilding(ctitle, "ca_study") == 1 &&
                      hasBuilding(ctitle, "ca_study") == 0,
                  "removing a building the holding does not have is a no-op in the writer: the "
                  "call runs and the vector stays empty");
        }
    } else {
        Check(false, "the title fixture is available for the has_building cases");
    }


    static alignas(16) unsigned char stranger[0x40];
    std::memset(stranger, 0, sizeof(stranger));
    const std::size_t holderMark = g_pluginLog.size();
    Check(holderOf(stranger) == nullptr,
          "an object that is neither shape answers null");
    Check(g_pluginLog.size() == holderMark + 1 &&
              g_pluginLog[holderMark].find("Title.Holder") != std::string::npos,
          "and the refusal is one line naming Title.Holder");

    std::size_t mark = g_pluginLog.size();
    void* refused = reinterpret_cast<void*>(&refused);
    Check(get(static_cast<int>(kStandInTitleCount), &refused) == 0 && refused == nullptr,
          "an id one past the pool refuses and clears the out pointer");
    Check(g_pluginLog.size() == mark + 1 &&
              g_pluginLog[mark].find("Title.Get(7483)") != std::string::npos,
          "the refusal is one line naming the id");
    mark = g_pluginLog.size();
    refused = reinterpret_cast<void*>(&refused);
    Check(get(static_cast<int>(kStandInTitleCount), &refused) == 0 && refused == nullptr &&
              g_pluginLog.size() == mark,
          "the same id is not reported a second time");

    void* savedEntry = g_titleEntries[9].slot;
    g_titleEntries[9].slot = nullptr;
    mark = g_pluginLog.size();
    refused = reinterpret_cast<void*>(&refused);
    Check(get(9, &refused) == 0 && refused == nullptr,
          "a slot whose entry does not point back at it is refused");
    Check(g_pluginLog.size() == mark + 1 && g_pluginLog[mark].find("Title.Get(9)") != std::string::npos,
          "the unowned slot is one line naming the id");
    g_titleEntries[9].slot = savedEntry;

    int namedRefusals = 0;
    for (int id = 7490; id <= 7503; ++id) {
        std::size_t before = g_pluginLog.size();
        void* beyond = nullptr;
        if (get(id, &beyond) == 0 && g_pluginLog.size() == before + 1 &&
            g_pluginLog[before].find("Title.Get(") != std::string::npos) {
            ++namedRefusals;
        }
    }
    Check(namedRefusals == 14,
          "the first 16 distinct refused ids each name themselves (7483, 9 and these 14)");
    mark = g_pluginLog.size();
    void* beyond = nullptr;
    Check(get(7504, &beyond) == 0 && beyond == nullptr,
          "the 17th distinct refused id still refuses");
    Check(g_pluginLog.size() == mark + 1 &&
              g_pluginLog[mark].find("further distinct refusals are silent") != std::string::npos,
          "and the full table says once that further refusals are silent");
    mark = g_pluginLog.size();
    Check(get(7504, &beyond) == 0 && get(7505, &beyond) == 0 && g_pluginLog.size() == mark,
          "a repeat and a further new id write no line once the table is full");

    static alignas(16) unsigned char emptyNameTitle[0x80];
    std::memset(emptyNameTitle, 0, sizeof(emptyNameTitle));
    PlaceCtitleName(emptyNameTitle, "", 0);
    unsigned char* record3 = StandInTitleRecord(3);
    void* savedCtitle = nullptr;
    std::memcpy(&savedCtitle, record3 + ck2net::kTitleRecordCtitleOffset, sizeof(savedCtitle));
    void* replacement = emptyNameTitle;
    std::memcpy(record3 + ck2net::kTitleRecordCtitleOffset, &replacement, sizeof(replacement));
    Check(name(record3, text, sizeof(text)) == 0 && text[0] == '\0',
          "a real empty name is an empty string, not null");
    Check(idOf(record3) == 3, "and it is still title 3");

    static alignas(16) unsigned char badNameTitle[0x80];
    std::memset(badNameTitle, 0, sizeof(badNameTitle));
    PlaceCtitleName(badNameTitle, "bad\x81" "name", 8);
    replacement = badNameTitle;
    std::memcpy(record3 + ck2net::kTitleRecordCtitleOffset, &replacement, sizeof(replacement));
    mark = g_pluginLog.size();
    Check(name(record3, text, sizeof(text)) == -1 && text[0] == '\0',
          "a 0x81 byte answers null, not a substituted character");
    Check(g_pluginLog.size() == mark + 1 && g_pluginLog[mark].find("0x81") != std::string::npos,
          "and one line names the byte");
    mark = g_pluginLog.size();
    Check(name(record3, text, sizeof(text)) == -1 && g_pluginLog.size() == mark,
          "a second read of the same byte is silent");
    std::memcpy(record3 + ck2net::kTitleRecordCtitleOffset, &savedCtitle, sizeof(savedCtitle));

    Check(name(nullptr, text, sizeof(text)) == -1 && name(record3, nullptr, 0) == -1,
          "a null title or buffer is refused with -1");
    Check(idOf(nullptr) == -1, "a null object has no id");

    {
        static alignas(16) unsigned char corruptTitle[0x100];
        static alignas(16) unsigned char heapName[0x40];
        std::memset(corruptTitle, 0, sizeof(corruptTitle));
        std::memset(heapName, 0, sizeof(heapName));

        void* originalTitle = nullptr;
        std::memcpy(&originalTitle, record3 + ck2net::kTitleRecordCtitleOffset,
                    sizeof(originalTitle));
        void* scratch = corruptTitle;
        std::memcpy(record3 + ck2net::kTitleRecordCtitleOffset, &scratch, sizeof(scratch));

        std::uint64_t zero = 0;
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x10, &zero, sizeof(zero));
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x18, &zero, sizeof(zero));
        Check(name(record3, text, sizeof(text)) == -1 && text[0] == '\0',
              "a capacity below the inline 15 is a refusal, not a read");

        const std::uint64_t fifteen = 0xf;
        const std::uint64_t sixteen = 0x10;
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x18, &fifteen, sizeof(fifteen));
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x10, &sixteen, sizeof(sixteen));
        Check(name(record3, text, sizeof(text)) == -1,
              "a size past the capacity is a refusal, not a read");

        const std::uint64_t bigCapacity = ck2net::kTitleNameMax + 1;
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x18, &bigCapacity,
                    sizeof(bigCapacity));
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x10, &zero, sizeof(zero));
        Check(name(record3, text, sizeof(text)) == -1,
              "a capacity past 4,096 is a refusal, not a read");

        const std::uint64_t heapCapacity = 0x20;
        const std::uint64_t heapSize = 4;
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x10, &heapSize, sizeof(heapSize));
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x18, &heapCapacity,
                    sizeof(heapCapacity));
        void* misaligned = heapName + 1;
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset, &misaligned, sizeof(misaligned));
        Check(name(record3, text, sizeof(text)) == -1,
              "a heap pointer that is not 8-byte aligned is a refusal, not a read");

        std::memcpy(heapName, "heap", heapSize);
        void* aligned = heapName;
        std::memcpy(corruptTitle + ck2net::kTitleNameOffset, &aligned, sizeof(aligned));
        Check(name(record3, text, sizeof(text)) == 4 && std::strcmp(text, "heap") == 0,
              "an aligned heap name is read");

        SYSTEM_INFO pageInfo{};
        GetSystemInfo(&pageInfo);
        auto* guardPages = static_cast<unsigned char*>(
            VirtualAlloc(nullptr, pageInfo.dwPageSize * 2, MEM_COMMIT | MEM_RESERVE,
                         PAGE_READWRITE));
        Check(guardPages != nullptr, "the guard-page fixture is allocated");
        if (guardPages != nullptr) {
            DWORD previousGuard = 0;
            VirtualProtect(guardPages + pageInfo.dwPageSize, pageInfo.dwPageSize, PAGE_NOACCESS,
                           &previousGuard);

            unsigned char* guardTitle =
                guardPages + pageInfo.dwPageSize - ck2net::kTitleNameOffset;
            void* guarded = guardTitle;
            std::memcpy(record3 + ck2net::kTitleRecordCtitleOffset, &guarded, sizeof(guarded));
            mark = g_pluginLog.size();
            Check(name(record3, text, sizeof(text)) == -1 && text[0] == '\0',
                  "a CTitle whose string header is in a no-access page is refused");
            Check(g_pluginLog.size() == mark + 1 &&
                      g_pluginLog[mark].find("string header is not in a committed page") !=
                          std::string::npos,
                  "and the refusal is one line naming the unreadable header");

            void* scratchAgain = corruptTitle;
            std::memcpy(record3 + ck2net::kTitleRecordCtitleOffset, &scratchAgain,
                        sizeof(scratchAgain));
            std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x10, &heapSize,
                        sizeof(heapSize));
            std::memcpy(corruptTitle + ck2net::kTitleNameOffset + 0x18, &heapCapacity,
                        sizeof(heapCapacity));
            void* guardedBytes = guardPages + pageInfo.dwPageSize;
            std::memcpy(corruptTitle + ck2net::kTitleNameOffset, &guardedBytes,
                        sizeof(guardedBytes));
            mark = g_pluginLog.size();
            Check(name(record3, text, sizeof(text)) == -1 && text[0] == '\0',
                  "a heap string in a no-access page is refused");
            Check(g_pluginLog.size() == mark + 1 &&
                      g_pluginLog[mark].find("string bytes are not in a committed page") !=
                          std::string::npos,
                  "and the refusal is one line naming the unreadable bytes");

            VirtualFree(guardPages, 0, MEM_RELEASE);
        }

        std::memcpy(record3 + ck2net::kTitleRecordCtitleOffset, &originalTitle,
                    sizeof(originalTitle));
    }

    g_missingTitleCells = true;
    g_pluginLog.clear();
    load(&g_interface);
    Check(wired() == 0, "without the two cells the title entries are refused");
    bool titleRefusal = false;
    for (const std::string& line : g_pluginLog) {
        if (line.find("the title entries are not wired") != std::string::npos) titleRefusal = true;
    }
    Check(titleRefusal, "the refusal says Get resolves nothing, not a guessed slot");
    mark = g_pluginLog.size();
    refused = reinterpret_cast<void*>(&refused);
    Check(get(0, &refused) == 0 && refused == nullptr && g_pluginLog.size() == mark + 1,
          "a refused TitleGet answers no title, with one line between the entries");
    mark = g_pluginLog.size();
    Check(name(StandInTitleRecord(0), text, sizeof(text)) == -1 && text[0] == '\0' &&
              g_pluginLog.size() == mark,
          "a refused TitleName answers -1 and an empty string, with no second line");
    Check(idOf(StandInTitleRecord(0)) == -1 && g_pluginLog.size() == mark,
          "a refused TitleId answers -1, with no second line");
    g_missingTitleCells = false;

    g_missingEmptyTitleCell = true;
    g_pluginLog.clear();
    load(&g_interface);
    Check(wired() == 0, "without empty_title_cell the title entries are refused");
    mark = g_pluginLog.size();
    Check(name(StandInTitleRecord(0), text, sizeof(text)) == -1 && text[0] == '\0' &&
              g_pluginLog.size() == mark,
          "a missing empty-title id refuses the name instead of comparing a null cell");
    g_missingEmptyTitleCell = false;

    g_pluginLog.clear();
    Check(load(&g_interface), "the plugin loads again with the title cells");
    Check(wired() == 1, "and the title entries are wired again");
}

}  // namespace ck2net_test
