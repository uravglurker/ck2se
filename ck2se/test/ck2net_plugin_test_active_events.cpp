// GET /game/events/active and POST /game/events/choice core (ABI 169/170): stand-in world,
// gui manager window list, event window/event/context/character and instantTextBox elements;
// proves listing, rendered text/option extraction, token stability/staleness and the click-path
// selection arguments and fault mapping without the game.
#include "ck2net_plugin_test_fixture.h"
#include "ck2net_active_events.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace ck2net_test {

namespace {

std::mutex g_activeLogMutex;
std::vector<std::string> g_activeLog;

void ActiveTestLog(int /*level*/, const char* text) {
    std::lock_guard<std::mutex> lock(g_activeLogMutex);
    g_activeLog.push_back(text != nullptr ? text : "");
}

void ClearActiveLog() {
    std::lock_guard<std::mutex> lock(g_activeLogMutex);
    g_activeLog.clear();
}

int CountActiveLog(const char* needle) {
    std::lock_guard<std::mutex> lock(g_activeLogMutex);
    int count = 0;
    for (const std::string& line : g_activeLog) {
        if (line.find(needle) != std::string::npos) ++count;
    }
    return count;
}

template <std::size_t N>
struct Block {
    alignas(16) unsigned char data[N] = {};
};

template <typename T>
void Put(void* base, std::size_t offset, T value) {
    std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(T));
}

template <typename T>
T Get(const void* base, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const unsigned char*>(base) + offset, sizeof(T));
    return value;
}

// The element-name vectors hold the .gui names already lowercased; FUN_140CE8D30 lowercases the
// query (FUN_140CDE510) before comparing them.
std::string StoredElementName(const std::string& name) {
    std::string stored = name;
    for (char& c : stored) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
    return stored;
}

// A marker object per fake class vtable; the core compares the pointer, never calls it.
char act_vtEventWindow = 0;
char act_vtInstantText = 0;
char act_vtGuiWindow = 0;
char act_vtGuiButton = 0;
char act_vtContext = 0;
// The succession view vtable: slot 3 is the proceed_button click target (0x14108D470 slot 3).
void* act_successionVtable[4] = {};

void WriteMsString(void* object, std::size_t offset, const std::string& value,
                   std::deque<std::string>& store) {
    unsigned char* target = static_cast<unsigned char*>(object) + offset;
    std::memset(target, 0, 0x20);
    if (value.size() < 0x10) {
        if (!value.empty()) std::memcpy(target, value.data(), value.size());
        Put<std::uint64_t>(target, 0x10, value.size());
        Put<std::uint64_t>(target, 0x18, 0x0f);
        return;
    }
    store.push_back(value);
    Put<const char*>(target, 0, store.back().c_str());
    Put<std::uint64_t>(target, 0x10, value.size());
    Put<std::uint64_t>(target, 0x18, value.size());
}

struct OptionSpec {
    int rawIndex = 0;
    std::string text;
    std::string instanceName;  // empty: "<eventId>_<rawIndex>"
};

struct WindowSpec {
    int serial = 1;
    bool hasKind = true;
    int kind = 0;
    std::string scriptId = "percas.2";
    int eventId = 1000002;
    int variant = 0;
    bool ready = true;
    std::string title = "A Title";
    std::string description = "Hello world";
    bool split = false;
    std::string decorative;
    std::string firstPart;
    bool omitTitleElement = false;
    bool omitDescriptionElement = false;
    bool hasCharacter = false;
    int characterId = 0;
    std::string characterName;
    int provinceMarker = 0;
    int provinceRaw = 0;
    std::vector<OptionSpec> options;
    // Default acknowledgement button on a zero-option window (message event windows show the
    // Message_Ok guiButton; plain zero-option windows leave it hidden).
    bool addMessageOk = false;
    bool messageOkVisible = true;
    bool messageOkHiddenByCode = false;
    bool messageOkHasTextObject = true;
    std::string messageOkLabel = "Ok";
};

struct BuiltWindow {
    Block<0x7d8>* window = nullptr;
    Block<0x2c8>* event = nullptr;
    Block<0x540>* guiWindow = nullptr;
};

struct TestScene {
    Block<0x440> world;
    Block<0x6800> idler;
    Block<0x200> player;
    Block<0x400> guiManager;
    std::deque<std::string> strings;
    std::vector<std::unique_ptr<Block<0x7d8>>> windows;
    std::vector<std::unique_ptr<Block<0x2c8>>> events;
    std::vector<std::unique_ptr<Block<0x540>>> guiWindows;
    std::vector<std::unique_ptr<Block<0x200>>> characters;
    std::vector<std::unique_ptr<Block<0x1b8>>> texts;
    std::vector<std::unique_ptr<Block<0x100>>> buttons;
    std::vector<std::unique_ptr<Block<0x140>>> defaultButtons;
    std::vector<std::unique_ptr<Block<0x140>>> buttonTexts;
    std::vector<std::unique_ptr<Block<0x20>>> optionNodes;
    std::vector<std::unique_ptr<Block<0x20>>> windowNodes;
    std::vector<std::unique_ptr<std::vector<unsigned char>>> nameVectors;
    std::vector<std::unique_ptr<std::vector<void*>>> elementVectors;
    // Per-event raw option pointer vector (event+0x150..+0x158): the tooltip bounds check reads
    // its range; the stand-in tooltip builder does not dereference the entries.
    std::vector<std::unique_ptr<std::vector<void*>>> optionVectors;
    std::vector<BuiltWindow> built;
    // Succession dialog (non-event window): view at idler+0x6728, shown gui window + proceed_button.
    bool successionVisible = false;
    std::string successionTitle = "Succession";
    std::string successionDescription = "Comte Ranulf has given up the ghost.";
    std::string proceedLabel = "So be it";
    bool omitProceedButton = false;
    bool proceedVisible = true;
    bool proceedHasTextObject = true;
    std::unique_ptr<Block<0x170>> successionView;
    std::unique_ptr<Block<0x540>> successionGui;

    void Build(const std::vector<WindowSpec>& specs) {
        built.reserve(specs.size());
        Put<void*>(&world, 0x370, &guiManager);
        // Active player (world+0x3f0) with the valid bit: the engine event-wait stop requires it.
        Put<unsigned char>(player.data, 0x1e9, 2);
        Put<void*>(&world, 0x3f0, &player);
        Put<void*>(idler.data, 0x6728, nullptr);
        // The engine window builder increments idler+0x16c8 through idler vtable slot +0x248
        // (0x1406EAA00#L2711) for every event window it creates; the visible succession dialog
        // increments it once too (0x140A2F7F0#L367-L369).
        Put<int>(idler.data, 0x16c8,
                 static_cast<int>(specs.size()) + (successionVisible ? 1 : 0));
        std::uintptr_t previousNode = 0;
        Put<void*>(&guiManager, 0x330, nullptr);
        for (const WindowSpec& spec : specs) {
            auto window = std::make_unique<Block<0x7d8>>();
            auto event = std::make_unique<Block<0x2c8>>();
            auto guiWindow = std::make_unique<Block<0x540>>();
            auto& character = spec.hasCharacter;

            Put<void*>(window->data, 0x00, &act_vtEventWindow);
            Put<int>(window->data, 0x08, 2);
            Put<void*>(window->data, 0x48, guiWindow->data);
            Put<void*>(window->data, 0x50, &guiManager);
            Put<void*>(window->data, 0x58, event->data);
            Put<void*>(window->data, 0x60, &act_vtContext);
            Put<unsigned char>(window->data, 0x168, spec.ready ? 1 : 0);
            Put<int>(window->data, 0x760, spec.serial);
            Put<int>(window->data, 0x7b0, spec.variant);
            Put<void*>(window->data, 0x710, nullptr);

            Put<int>(event->data, 0x1f8, spec.hasKind ? spec.kind : 99);
            WriteMsString(event->data, 0x280, spec.scriptId, strings);
            Put<int>(event->data, 0x2a0, spec.eventId);
            int maxRawIndex = -1;
            for (const OptionSpec& candidate : spec.options) {
                if (candidate.rawIndex > maxRawIndex) maxRawIndex = candidate.rawIndex;
            }
            if (maxRawIndex >= 0) {
                auto optionVector = std::make_unique<std::vector<void*>>(
                    static_cast<std::size_t>(maxRawIndex + 1), nullptr);
                Put<void*>(event->data, 0x150, optionVector->data());
                Put<void*>(event->data, 0x158, optionVector->data() + optionVector->size());
                optionVectors.push_back(std::move(optionVector));
            }

            void* characterPtr = nullptr;
            if (character) {
                auto block = std::make_unique<Block<0x200>>();
                Put<unsigned char>(block->data, 0x1e9, 2);
                Put<int>(block->data, 0x14, spec.characterId);
                WriteMsString(block->data, 0x38, spec.characterName, strings);
                characterPtr = block->data;
                characters.push_back(std::move(block));
            }
            Put<void*>(window->data, 0x60 + 0x48, characterPtr);
            Put<int>(window->data, 0x60 + 0x10, spec.provinceMarker);
            Put<int>(window->data, 0x60 + 0x14, spec.provinceRaw);

            Put<void*>(guiWindow->data, 0x00, &act_vtGuiWindow);

            std::vector<std::string> declaredNames;
            std::vector<void*> elements;
            auto addText = [&](const std::string& declaredName, const std::string& text,
                               const std::string& instanceName) {
                auto block = std::make_unique<Block<0x1b8>>();
                Put<void*>(block->data, 0x00, &act_vtInstantText);
                WriteMsString(block->data, 0x10,
                              instanceName.empty() ? declaredName : instanceName, strings);
                WriteMsString(block->data, 0x130, text, strings);
                declaredNames.push_back(declaredName);
                elements.push_back(block->data);
                texts.push_back(std::move(block));
            };

            if (!spec.omitTitleElement) {
                if (spec.split)
                    addText("decorative_letter", spec.decorative, "");
                addText("Title", spec.title, "");
            }
            if (!spec.omitDescriptionElement) {
                if (spec.split)
                    addText("Description_firstpart", spec.firstPart, "");
                addText("Description", spec.description, "");
            }

            std::uintptr_t previousOptionNode = 0;
            for (std::size_t index = 0; index < spec.options.size(); ++index) {
                const OptionSpec& option = spec.options[index];
                std::string instance = option.instanceName;
                if (instance.empty()) {
                    const int prefix = spec.eventId > 0 ? spec.eventId : 1;
                    instance = std::to_string(prefix) + "_" + std::to_string(option.rawIndex);
                }
                addText("EventOptionText" + std::to_string(index + 1), option.text, instance);
                auto button = std::make_unique<Block<0x100>>();
                Put<void*>(button->data, 0x00, &act_vtGuiButton);
                WriteMsString(button->data, 0x10, instance, strings);
                auto node = std::make_unique<Block<0x20>>();
                Put<void*>(node->data, 0x00, button->data);
                Put<void*>(node->data, 0x10, nullptr);
                if (previousOptionNode != 0)
                    Put<void*>(reinterpret_cast<void*>(previousOptionNode), 0x10, node->data);
                else
                    Put<void*>(window->data, 0x710, node->data);
                previousOptionNode = reinterpret_cast<std::uintptr_t>(node->data);
                buttons.push_back(std::move(button));
                optionNodes.push_back(std::move(node));
            }

            std::vector<std::string> storedNames;
            storedNames.reserve(declaredNames.size());
            for (const std::string& declared : declaredNames)
                storedNames.push_back(StoredElementName(declared));
            auto names = std::make_unique<std::vector<unsigned char>>(storedNames.size() * 0x20);
            auto pointers = std::make_unique<std::vector<void*>>(elements.size());
            for (std::size_t index = 0; index < storedNames.size(); ++index) {
                WriteMsString(names->data(), index * 0x20, storedNames[index], strings);
                (*pointers)[index] = elements[index];
            }
            Put<void*>(guiWindow->data, 0x500,
                       elements.empty() ? nullptr : static_cast<void*>(pointers->data()));
            Put<void*>(guiWindow->data, 0x508,
                       elements.empty() ? nullptr
                                        : static_cast<void*>(pointers->data() + elements.size()));
            Put<void*>(guiWindow->data, 0x518,
                       declaredNames.empty() ? nullptr : static_cast<void*>(names->data()));
            Put<void*>(guiWindow->data, 0x520,
                       declaredNames.empty()
                           ? nullptr
                           : static_cast<void*>(names->data() + declaredNames.size() * 0x20));
            nameVectors.push_back(std::move(names));
            elementVectors.push_back(std::move(pointers));

            if (spec.addMessageOk) {
                auto textBlock = std::make_unique<Block<0x140>>();
                if (!spec.messageOkLabel.empty())
                    WriteMsString(textBlock->data, 0x108, spec.messageOkLabel, strings);
                auto button = std::make_unique<Block<0x140>>();
                Put<void*>(button->data, 0x00, &act_vtGuiButton);
                WriteMsString(button->data, 0x10, "Message_Ok", strings);
                unsigned char flags = spec.messageOkVisible ? 0x04 : 0x00;
                Put<unsigned char>(button->data, 0x5d, flags);
                Put<unsigned char>(button->data, 0x88,
                                   spec.messageOkHiddenByCode ? 1 : 0);
                Put<void*>(button->data, 0xe0,
                           spec.messageOkHasTextObject ? textBlock->data : nullptr);
                if (!spec.messageOkLabel.empty())
                    WriteMsString(button->data, 0x108, spec.messageOkLabel, strings);
                std::vector<void*> buttonPointers{button->data};
                auto buttonNames = std::make_unique<std::vector<unsigned char>>(0x20);
                WriteMsString(buttonNames->data(), 0, StoredElementName("Message_Ok"), strings);
                auto buttonPointersVec = std::make_unique<std::vector<void*>>(buttonPointers);
                Put<void*>(guiWindow->data, 0x470, buttonPointersVec->data());
                Put<void*>(guiWindow->data, 0x478, buttonPointersVec->data() + 1);
                Put<void*>(guiWindow->data, 0x488, buttonNames->data());
                Put<void*>(guiWindow->data, 0x490,
                           buttonNames->data() + static_cast<std::ptrdiff_t>(0x20));
                buttonTexts.push_back(std::move(textBlock));
                defaultButtons.push_back(std::move(button));
                nameVectors.push_back(std::move(buttonNames));
                elementVectors.push_back(std::move(buttonPointersVec));
            }

            auto windowNode = std::make_unique<Block<0x20>>();
            Put<void*>(windowNode->data, 0x00, window->data);
            Put<void*>(windowNode->data, 0x10, nullptr);
            if (previousNode != 0)
                Put<void*>(reinterpret_cast<void*>(previousNode), 0x10, windowNode->data);
            else
                Put<void*>(&guiManager, 0x330, windowNode->data);
            previousNode = reinterpret_cast<std::uintptr_t>(windowNode->data);

            BuiltWindow handle{window.get(), event.get(), guiWindow.get()};
            windows.push_back(std::move(window));
            events.push_back(std::move(event));
            guiWindows.push_back(std::move(guiWindow));
            windowNodes.push_back(std::move(windowNode));
            built.push_back(handle);
        }
        if (successionVisible) BuildSuccession();
    }

    void BuildSuccession() {
        auto guiWindow = std::make_unique<Block<0x540>>();
        Put<void*>(guiWindow->data, 0x00, &act_vtGuiWindow);
        std::vector<std::string> declaredNames;
        std::vector<void*> elements;
        auto addText = [&](const std::string& declaredName, const std::string& text) {
            auto block = std::make_unique<Block<0x1b8>>();
            Put<void*>(block->data, 0x00, &act_vtInstantText);
            WriteMsString(block->data, 0x10, declaredName, strings);
            WriteMsString(block->data, 0x130, text, strings);
            declaredNames.push_back(declaredName);
            elements.push_back(block->data);
            texts.push_back(std::move(block));
        };
        addText("header_label", successionTitle);
        addText("dead_desc_text", successionDescription);
        std::vector<std::string> storedNames;
        for (const std::string& declared : declaredNames)
            storedNames.push_back(StoredElementName(declared));
        auto names = std::make_unique<std::vector<unsigned char>>(storedNames.size() * 0x20);
        auto pointers = std::make_unique<std::vector<void*>>(elements.size());
        for (std::size_t index = 0; index < storedNames.size(); ++index) {
            WriteMsString(names->data(), index * 0x20, storedNames[index], strings);
            (*pointers)[index] = elements[index];
        }
        Put<void*>(guiWindow->data, 0x500, pointers->data());
        Put<void*>(guiWindow->data, 0x508, pointers->data() + elements.size());
        Put<void*>(guiWindow->data, 0x518, names->data());
        Put<void*>(guiWindow->data, 0x520,
                   names->data() + static_cast<std::ptrdiff_t>(storedNames.size() * 0x20));
        nameVectors.push_back(std::move(names));
        elementVectors.push_back(std::move(pointers));

        if (!omitProceedButton) {
            auto textBlock = std::make_unique<Block<0x140>>();
            if (!proceedLabel.empty())
                WriteMsString(textBlock->data, 0x108, proceedLabel, strings);
            auto button = std::make_unique<Block<0x140>>();
            Put<void*>(button->data, 0x00, &act_vtGuiButton);
            WriteMsString(button->data, 0x10, "proceed_button", strings);
            Put<unsigned char>(button->data, 0x5d, proceedVisible ? 0x04 : 0x00);
            Put<unsigned char>(button->data, 0x88, 0);
            Put<void*>(button->data, 0xe0,
                       proceedHasTextObject ? textBlock->data : nullptr);
            if (!proceedLabel.empty())
                WriteMsString(button->data, 0x108, proceedLabel, strings);
            auto buttonPointers = std::make_unique<std::vector<void*>>(1);
            (*buttonPointers)[0] = button->data;
            auto buttonNames = std::make_unique<std::vector<unsigned char>>(0x20);
            WriteMsString(buttonNames->data(), 0, StoredElementName("proceed_button"), strings);
            Put<void*>(guiWindow->data, 0x470, buttonPointers->data());
            Put<void*>(guiWindow->data, 0x478, buttonPointers->data() + 1);
            Put<void*>(guiWindow->data, 0x488, buttonNames->data());
            Put<void*>(guiWindow->data, 0x490,
                       buttonNames->data() + static_cast<std::ptrdiff_t>(0x20));
            buttonTexts.push_back(std::move(textBlock));
            defaultButtons.push_back(std::move(button));
            nameVectors.push_back(std::move(buttonNames));
            elementVectors.push_back(std::move(buttonPointers));
        }

        auto view = std::make_unique<Block<0x170>>();
        Put<void*>(view->data, 0x00, &act_successionVtable[0]);
        Put<void*>(view->data, 0x138, guiWindow->data);
        Put<unsigned char>(guiWindow->data, 0x85, 0x04);  // visible (element +0x5d)
        Put<void*>(idler.data, 0x6728, view->data);
        successionGui = std::move(guiWindow);
        successionView = std::move(view);
    }
};

// Stand-in for the engine's GUI-manager update FUN_14063C580 (#L33-L50, #L117-L145):
// it calls each window's tick FUN_1406F37A0, which returns window+0x168 (#L132), and unlinks
// the window list node when the tick returns 0. The window destructor FUN_1406F0080#L17 then
// decrements the engine event-wait counter idler+0x16c8 through idler vtable slot +0x250.
void SimulateEngineGuiTick(TestScene& scene) {
    void* guiManager = Get<void*>(scene.world.data, 0x370);
    if (guiManager == nullptr) return;
    std::uintptr_t linkAddress =
        reinterpret_cast<std::uintptr_t>(guiManager) + 0x330;
    std::uintptr_t node = 0;
    std::memcpy(&node, reinterpret_cast<const void*>(linkAddress), sizeof(node));
    while (node != 0) {
        void* window = nullptr;
        std::memcpy(&window, reinterpret_cast<const void*>(node), sizeof(window));
        std::uintptr_t next = 0;
        std::memcpy(&next, reinterpret_cast<const void*>(node + 0x10), sizeof(next));
        const unsigned char ready =
            window != nullptr ? Get<unsigned char>(window, 0x168) : 0;
        if (ready == 0) {
            std::memcpy(reinterpret_cast<void*>(linkAddress), &next, sizeof(next));
            const int waiting = Get<int>(scene.idler.data, 0x16c8);
            if (waiting > 0) Put<int>(scene.idler.data, 0x16c8, waiting - 1);
        } else {
            linkAddress = node + 0x10;
        }
        node = next;
    }
}

// ---- selection sink stand-ins -------------------------------------------------------------
int act_sessionCalls = 0;
void* act_lastSessionGuiManager = nullptr;
Block<0x400> act_fakeSessionBlock;
void* act_fakeSession = nullptr;

void SetSessionGate(unsigned char s5d, unsigned char s392, unsigned char s3f0) {
    std::memset(act_fakeSessionBlock.data, 0, sizeof(act_fakeSessionBlock.data));
    Put<unsigned char>(act_fakeSessionBlock.data, 0x5d, s5d);
    Put<unsigned char>(act_fakeSessionBlock.data, 0x392, s392);
    Put<unsigned char>(act_fakeSessionBlock.data, 0x3f0, s3f0);
    act_fakeSession = act_fakeSessionBlock.data;
}
int act_allocateCalls = 0;
int act_createCalls = 0;
int act_enqueueCalls = 0;
int act_destroyCalls = 0;
void* act_lastAllocated = nullptr;
void* act_lastCreateCommand = nullptr;
void* act_lastCreateEvent = nullptr;
void* act_lastCreateContext = nullptr;
int act_lastCreateRaw = -1;
int act_lastCreateSerial = -1;
void* act_lastEnqueueSession = nullptr;
void* act_lastEnqueueCommand = nullptr;
bool act_failAllocateNull = false;
bool act_faultCreate = false;
bool act_faultEnqueue = false;

using CmdDestroyFn = void(__cdecl*)(void*, int);
void* act_fakeCommandVtable[2] = {};

void __cdecl TestCommandDestroy(void* command, int deleteFlag) {
    ++act_destroyCalls;
    if (deleteFlag != 0) std::free(command);
}

void* __cdecl TestAllocate(std::size_t size) {
    ++act_allocateCalls;
    if (act_failAllocateNull) return nullptr;
    void* memory = std::calloc(1, size);
    act_lastAllocated = memory;
    if (memory != nullptr) Put<void*>(memory, 0, act_fakeCommandVtable);
    return memory;
}

void* TestSessionFn(void* guiManager) {
    ++act_sessionCalls;
    act_lastSessionGuiManager = guiManager;
    return act_fakeSession;
}

void* TestCreateCommand(void* command, void* event, void* context, int rawOption, int serial) {
    ++act_createCalls;
    act_lastCreateCommand = command;
    act_lastCreateEvent = event;
    act_lastCreateContext = context;
    act_lastCreateRaw = rawOption;
    act_lastCreateSerial = serial;
    if (act_faultCreate) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return nullptr;
    }
    if (command != nullptr) Put<void*>(command, 0, act_fakeCommandVtable);
    return command;
}

void TestEnqueueCommand(void* session, void* command) {
    ++act_enqueueCalls;
    act_lastEnqueueSession = session;
    act_lastEnqueueCommand = command;
    if (act_faultEnqueue) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
    }
}

int act_fakePhase = 3;
void* act_fakeWorld = nullptr;
void* act_fakeIdler = nullptr;

int act_messageOkCalls = 0;
void* act_lastMessageOkWindow = nullptr;
bool act_faultMessageOk = false;
void TestMessageOkClick(void* window) {
    ++act_messageOkCalls;
    act_lastMessageOkWindow = window;
    if (act_faultMessageOk) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return;
    }
    if (window != nullptr) Put<unsigned char>(window, 0x168, 0);
}

int act_successionProceedCalls = 0;
void* act_lastSuccessionView = nullptr;
bool act_faultSuccessionProceed = false;
void TestSuccessionProceed(void* view) {
    ++act_successionProceedCalls;
    act_lastSuccessionView = view;
    if (act_faultSuccessionProceed) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return;
    }
    void* guiWindow = nullptr;
    if (view != nullptr) std::memcpy(&guiWindow, static_cast<unsigned char*>(view) + 0x138, 8);
    if (guiWindow != nullptr) {
        unsigned char* flags = static_cast<unsigned char*>(guiWindow) + 0x85;
        if ((*flags & 0x04) != 0) {
            *flags &= ~static_cast<unsigned char>(0x04);
            if (act_fakeIdler != nullptr) {
                int* waiting = reinterpret_cast<int*>(static_cast<unsigned char*>(act_fakeIdler) + 0x16c8);
                if (*waiting > 0) *waiting -= 1;
            }
        }
    }
}

int TestSessionPointers(void** outWorld, void** outIdler) {
    if (outWorld != nullptr) *outWorld = act_fakePhase == 3 ? act_fakeWorld : nullptr;
    if (outIdler != nullptr) *outIdler = act_fakePhase == 3 ? act_fakeIdler : nullptr;
    return act_fakePhase;
}

// ---- option tooltip builder stand-ins (FUN_1406C7520 / FUN_1400AF430) ---------------------
int act_tooltipCalls = 0;
void* act_lastTooltipEvent = nullptr;
void* act_lastTooltipOut = nullptr;
void* act_lastTooltipContext = nullptr;
int act_lastTooltipRawIndex = -1;
int act_lastTooltipContextD0 = -1;
int act_destroyStringCalls = 0;
bool act_faultTooltip = false;
bool act_faultDestroyString = false;
std::vector<std::string> act_tooltipTexts;

void WriteEngineString(void* out, const std::string& value) {
    unsigned char* target = static_cast<unsigned char*>(out);
    std::memset(target, 0, 0x20);
    std::uint64_t size = value.size();
    if (value.size() < 0x10) {
        if (!value.empty()) std::memcpy(target, value.data(), value.size());
        const std::uint64_t capacity = 0x0f;
        std::memcpy(target + 0x10, &size, 8);
        std::memcpy(target + 0x18, &capacity, 8);
        return;
    }
    char* data = static_cast<char*>(std::malloc(value.size() + 1));
    if (data != nullptr) {
        std::memcpy(data, value.data(), value.size());
        data[value.size()] = '\0';
    }
    std::memcpy(target, &data, 8);
    std::memcpy(target + 0x10, &size, 8);
    std::memcpy(target + 0x18, &size, 8);
}

void* TestOptionTooltip(void* event, void* outString, void* context, int rawIndex) {
    ++act_tooltipCalls;
    act_lastTooltipEvent = event;
    act_lastTooltipOut = outString;
    act_lastTooltipContext = context;
    act_lastTooltipRawIndex = rawIndex;
    act_lastTooltipContextD0 = -1;
    if (context != nullptr) {
        // FUN_1406D0D70: read ctx+0xd0, write old+index into ctx+0xc8/+0xcc, clear ctx+0xd5.
        int base = 0;
        std::memcpy(&base, static_cast<unsigned char*>(context) + 0xd0, 4);
        act_lastTooltipContextD0 = base;
        const int value = base + rawIndex + 1;
        std::memcpy(static_cast<unsigned char*>(context) + 0xc8, &value, 4);
        std::memcpy(static_cast<unsigned char*>(context) + 0xcc, &value, 4);
        *reinterpret_cast<unsigned char*>(static_cast<unsigned char*>(context) + 0xd5) = 0;
    }
    if (act_faultTooltip) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return outString;
    }
    const std::string text =
        rawIndex >= 0 && static_cast<std::size_t>(rawIndex) < act_tooltipTexts.size()
            ? act_tooltipTexts[static_cast<std::size_t>(rawIndex)]
            : std::string();
    WriteEngineString(outString, text);
    return outString;
}

void TestDestroyEngineString(void* string) {
    ++act_destroyStringCalls;
    if (act_faultDestroyString) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return;
    }
    unsigned char* target = static_cast<unsigned char*>(string);
    std::uint64_t capacity = 0;
    std::memcpy(&capacity, target + 0x18, 8);
    if (capacity > 0x0f) {
        void* data = nullptr;
        std::memcpy(&data, target, 8);
        std::free(data);
    }
    std::memset(target, 0, 0x20);
}

void* act_fakeGuiVtable[0x30] = {};

const void* act_hostIdentityEvent = nullptr;
std::string act_hostIdentityName;
int act_hostIdentityId = 0;
int act_hostIdentityCalls = 0;

bool TestHostEventIdentity(const void* event, char* outName, int outNameCapacity, int* outId) {
    ++act_hostIdentityCalls;
    if (event == nullptr || event != act_hostIdentityEvent) return false;
    if (outName != nullptr && outNameCapacity > 0)
        std::snprintf(outName, static_cast<std::size_t>(outNameCapacity), "%s",
                      act_hostIdentityName.c_str());
    if (outId != nullptr) *outId = act_hostIdentityId;
    return true;
}

ck2net::ActiveEventRuntime MakeRuntime() {
    ck2net::ActiveEventRuntime runtime{};
    runtime.version = ck2net::kActiveEventRuntimeVersion;
    runtime.sessionPointers = &TestSessionPointers;
    runtime.eventWindowVtable = &act_vtEventWindow;
    runtime.instantTextBoxVtable = &act_vtInstantText;
    runtime.guiWindowVtable = &act_vtGuiWindow;
    runtime.guiButtonVtable = &act_vtGuiButton;
    runtime.contextVtable = &act_vtContext;
    runtime.successionViewVtable = &act_successionVtable[0];
    runtime.allocate = &TestAllocate;
    runtime.createCommand = &TestCreateCommand;
    runtime.enqueueCommand = &TestEnqueueCommand;
    runtime.messageOkClick = &TestMessageOkClick;
    runtime.log = &ActiveTestLog;
    runtime.eventOptionTooltip = &TestOptionTooltip;
    runtime.destroyEngineString = &TestDestroyEngineString;
    runtime.hostEventIdentity = &TestHostEventIdentity;
    return runtime;
}

void ResetGlobals() {
    ClearActiveLog();
    act_fakePhase = 3;
    act_fakeWorld = nullptr;
    act_fakeIdler = nullptr;
    act_sessionCalls = 0;
    act_lastSessionGuiManager = nullptr;
    SetSessionGate(0, 1, 0);  // FUN_140C3AE70's gate accepts: 0x5d==0, 0x392!=0, 0x3f0==0
    act_allocateCalls = 0;
    act_createCalls = 0;
    act_enqueueCalls = 0;
    act_destroyCalls = 0;
    act_lastAllocated = nullptr;
    act_lastCreateCommand = nullptr;
    act_lastCreateEvent = nullptr;
    act_lastCreateContext = nullptr;
    act_lastCreateRaw = -1;
    act_lastCreateSerial = -1;
    act_lastEnqueueSession = nullptr;
    act_lastEnqueueCommand = nullptr;
    act_failAllocateNull = false;
    act_faultCreate = false;
    act_faultEnqueue = false;
    act_fakeCommandVtable[0] = reinterpret_cast<void*>(&TestCommandDestroy);
    act_fakeCommandVtable[1] = nullptr;
    act_fakeGuiVtable[0x1c] = reinterpret_cast<void*>(&TestSessionFn);
    act_messageOkCalls = 0;
    act_lastMessageOkWindow = nullptr;
    act_faultMessageOk = false;
    act_successionProceedCalls = 0;
    act_lastSuccessionView = nullptr;
    act_faultSuccessionProceed = false;
    act_successionVtable[3] = reinterpret_cast<void*>(&TestSuccessionProceed);
    act_tooltipCalls = 0;
    act_lastTooltipEvent = nullptr;
    act_lastTooltipOut = nullptr;
    act_lastTooltipContext = nullptr;
    act_lastTooltipRawIndex = -1;
    act_lastTooltipContextD0 = -1;
    act_destroyStringCalls = 0;
    act_faultTooltip = false;
    act_faultDestroyString = false;
    act_tooltipTexts.clear();
    act_hostIdentityEvent = nullptr;
    act_hostIdentityName.clear();
    act_hostIdentityId = 0;
    act_hostIdentityCalls = 0;
    ck2net::ResetActiveEventState();
}

void UseScene(TestScene& scene, int phase = 3) {
    ResetGlobals();
    Put<void*>(&scene.guiManager, 0x00, &act_fakeGuiVtable[0]);
    act_fakePhase = phase;
    act_fakeWorld = &scene.world;
    act_fakeIdler = &scene.idler;
    ck2net::ActiveEventRuntime runtime = MakeRuntime();
    ck2net::SetActiveEventRuntime(&runtime);
}

struct ParsedOption {
    int displayIndex = 0;
    int rawIndex = 0;
    std::string text;
    bool hasTooltip = false;
    std::string tooltip;
};

struct ParsedEvent {
    std::string token;
    bool hasEventName = false;
    std::string eventName;
    int eventId = -1;
    int kind = -1;
    int variant = -1;
    bool hasCharacter = false;
    int characterId = -1;
    std::string characterName;
    int provinceId = -1;
    std::string title;
    std::string description;
    std::vector<ParsedOption> options;
};

std::string BufferString(const unsigned char* buffer, std::size_t written, int offset) {
    if (offset < 0 || static_cast<std::size_t>(offset) >= written) return std::string();
    return std::string(reinterpret_cast<const char*>(buffer + offset));
}

unsigned char ReadEvents(std::vector<ParsedEvent>& out, int* outCount = nullptr,
                         int* outWritten = nullptr, bool includeTooltips = false) {
    out.clear();
    unsigned char* buffer = static_cast<unsigned char*>(std::calloc(1, 65536));
    int written = 0;
    int count = 0;
    const unsigned char status =
        includeTooltips
            ? ck2net::ReadActiveEventsWithTooltips(buffer, 65536, &written, &count)
            : ck2net::ReadActiveEvents(buffer, 65536, &written, &count);
    if (outCount != nullptr) *outCount = count;
    if (outWritten != nullptr) *outWritten = written;
    if (status != ck2net::kActiveEventsOk) {
        std::free(buffer);
        return status;
    }
    const int expectedVersion =
        includeTooltips ? ck2net::kActiveEventsTooltipsBufferVersion : 1;
    if (written < 16 || Get<int>(buffer, 0) != expectedVersion || Get<int>(buffer, 4) != 112) {
        std::free(buffer);
        return 0xFE;
    }
    const int headerCount = Get<int>(buffer, 8);
    const std::size_t writtenSize = static_cast<std::size_t>(written);
    for (int index = 0; index < headerCount; ++index) {
        const std::size_t record = 16 + static_cast<std::size_t>(index) * 112;
        ParsedEvent event;
        event.token = BufferString(buffer, writtenSize, Get<int>(buffer, record + 0));
        const int nameOffset = Get<int>(buffer, record + 4);
        event.hasEventName = nameOffset >= 0;
        if (event.hasEventName) event.eventName = BufferString(buffer, writtenSize, nameOffset);
        event.eventId = Get<int>(buffer, record + 8);
        event.kind = Get<int>(buffer, record + 12);
        event.variant = Get<int>(buffer, record + 16);
        const int characterId = Get<int>(buffer, record + 20);
        const int characterNameOffset = Get<int>(buffer, record + 24);
        if (characterId > 0 && characterNameOffset >= 0) {
            event.hasCharacter = true;
            event.characterId = characterId;
            event.characterName =
                BufferString(buffer, writtenSize, characterNameOffset);
        }
        event.provinceId = Get<int>(buffer, record + 28);
        event.title = BufferString(buffer, writtenSize, Get<int>(buffer, record + 32));
        event.description = BufferString(buffer, writtenSize, Get<int>(buffer, record + 36));
        const int optionCount = Get<int>(buffer, record + 40);
        for (int optionIndex = 0; optionIndex < optionCount && optionIndex < 4; ++optionIndex) {
            const std::size_t optionRecord = record + 48 + optionIndex * 16;
            ParsedOption option;
            option.displayIndex = Get<int>(buffer, optionRecord + 0);
            option.rawIndex = Get<int>(buffer, optionRecord + 4);
            option.text = BufferString(buffer, writtenSize, Get<int>(buffer, optionRecord + 8));
            const int tooltipOffset = Get<int>(buffer, optionRecord + 12);
            if (includeTooltips) {
                if (tooltipOffset >= 0) {
                    option.hasTooltip = true;
                    option.tooltip = BufferString(buffer, writtenSize, tooltipOffset);
                }
            } else if (tooltipOffset != 0) {
                std::free(buffer);
                return 0xFD;
            }
            event.options.push_back(option);
        }
        out.push_back(std::move(event));
    }
    std::free(buffer);
    return status;
}

std::string FindToken(const std::vector<ParsedEvent>& events, std::size_t index) {
    return index < events.size() ? events[index].token : std::string();
}

}  // namespace

void RunActiveEventTests() {
    std::printf("\n[active events: listing, text/options, tokens, selection, faults]\n");

    // ---- listing, rendered text/options, metadata, hidden raw option mapping ----
    {
        TestScene scene;
        std::vector<WindowSpec> specs;
        WindowSpec first;
        first.serial = 11;
        first.kind = 0;
        first.scriptId = "percas.2";
        first.eventId = 1000002;
        first.characterId = 42;
        first.characterName = "Ada";
        first.hasCharacter = true;
        first.provinceMarker = 1;
        first.provinceRaw = 0x12340007;
        first.options.push_back({2, "First visible"});
        first.options.push_back({5, "Second visible"});
        specs.push_back(first);

        WindowSpec second;
        second.serial = 12;
        second.hasKind = false;
        second.scriptId = "";
        second.eventId = 0;
        second.variant = 3;
        second.title = "Second title";
        second.description = "";
        specs.push_back(second);
        scene.Build(specs);
        UseScene(scene);

        std::vector<ParsedEvent> events;
        int count = 0;
        int written = 0;
        const unsigned char status = ReadEvents(events, &count, &written);
        Check(status == ck2net::kActiveEventsOk, "active events read answers ok");
        Check(count == 2 && events.size() == 2, "both displayed windows are listed in order");
        Check(written > 16 + 2 * 112, "the flat buffer carries the trailing strings");
        if (events.size() == 2) {
            const ParsedEvent& a = events[0];
            Check(!a.token.empty(), "the first event has an opaque token");
            Check(a.hasEventName && a.eventName == "percas.2", "event script id is read from +0x280");
            Check(a.eventId == 1000002, "numeric event id is read from +0x2a0");
            Check(a.kind == 0, "event kind is read from +0x1f8");
            Check(a.variant == 0, "window variant is read from +0x7b0");
            Check(a.hasCharacter && a.characterId == 42 && a.characterName == "Ada",
                  "character id/name are read from ctx+0x48");
            Check(a.provinceId == 7, "province id is read from the context marker slot");
            Check(a.title == "A Title", "rendered title comes from the Title element");
            Check(a.description == "Hello world",
                  "rendered description comes from the Description element");
            Check(a.options.size() == 2 && a.options[0].displayIndex == 0 &&
                      a.options[0].rawIndex == 2 && a.options[0].text == "First visible" &&
                      a.options[1].displayIndex == 1 && a.options[1].rawIndex == 5 &&
                      a.options[1].text == "Second visible",
                  "options keep on-screen order, rendered labels and raw indices from the name");
            const ParsedEvent& b = events[1];
            Check(b.token != a.token, "two displayed windows get distinct tokens");
            Check(!b.hasEventName && b.eventId == -1 && b.kind == -1,
                  "an unregistered/dynamic event omits identity and an out-of-range kind");
            Check(b.variant == 3, "a non-default window variant is reported");
            Check(!b.hasCharacter && b.provinceId == -1, "no character/province omits both fields");
            Check(b.title == "Second title" && b.description.empty(),
                  "an empty Description element reads as an empty string");
            Check(b.options.empty(), "an event with no options lists none");
        }

        // Repeated GET keeps the same tokens and unique sequence.
        std::vector<ParsedEvent> again;
        Check(ReadEvents(again) == ck2net::kActiveEventsOk && again.size() == 2,
              "a second read answers ok with both events");
        if (again.size() == 2 && events.size() == 2) {
            Check(again[0].token == events[0].token && again[1].token == events[1].token,
                  "tokens are stable across GETs for the same live windows");
        }
    }

    // ---- host-built event identity fallback: casper.6 / 23700006 from the host event table ----
    {
        TestScene scene;
        WindowSpec host;
        host.serial = 15;
        host.scriptId = "";
        host.eventId = 0;
        host.options.push_back({0, "I wasn't expecting anything less!"});
        WindowSpec engine;
        engine.serial = 16;
        engine.scriptId = "percas.2";
        engine.eventId = 1000002;
        WindowSpec unknown;
        unknown.serial = 17;
        unknown.scriptId = "";
        unknown.eventId = 0;
        scene.Build({host, engine, unknown});
        UseScene(scene);
        act_hostIdentityEvent = scene.built[0].event->data;
        act_hostIdentityName = "casper.6";
        act_hostIdentityId = 23700006;

        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 3,
              "a host-identity read lists all three windows");
        if (events.size() == 3) {
            Check(events[0].hasEventName && events[0].eventName == "casper.6" &&
                      events[0].eventId == 23700006,
                  "a host-built window fills event/eventId from the host table record");
            Check(events[1].hasEventName && events[1].eventName == "percas.2" &&
                      events[1].eventId == 1000002,
                  "engine +0x280/+0x2a0 identity wins over the host table");
            Check(!events[2].hasEventName && events[2].eventId == -1,
                  "a window matching no host record keeps event/eventId omitted");
        }
        Check(act_hostIdentityCalls == 2,
              "the host lookup runs only for windows missing engine identity");
        Check(ReadEvents(events, nullptr, nullptr, true) == ck2net::kActiveEventsOk &&
                  events.size() == 3 && events[0].hasEventName &&
                  events[0].eventName == "casper.6" && events[0].eventId == 23700006,
              "the tooltips read carries the same host identity");

        ck2net::ActiveEventRuntime noHost = MakeRuntime();
        noHost.hostEventIdentity = nullptr;
        ck2net::SetActiveEventRuntime(&noHost);
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 3 &&
                  !events[0].hasEventName && events[0].eventId == -1,
              "a null host identity callback leaves a host-built window's identity omitted");
    }

    // ---- split decorative/title and firstpart/description, CP1252 decode, long heap string ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 21;
        spec.scriptId = "ns.7";
        spec.eventId = 1000007;
        spec.split = true;
        spec.decorative = "T";
        spec.title = "he Long Rendered Title";  // >15 bytes: heap MSVC string
        spec.firstPart = "First part ";
        spec.description = "second part with Caf\xE9";
        spec.options.push_back({3, "All filtered fallback"});
        scene.Build({spec});
        UseScene(scene);

        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "split-layout window is listed");
        if (events.size() == 1) {
            Check(events[0].title == "The Long Rendered Title",
                  "split title concatenates decorative_letter + Title");
            const std::string expected = std::string("First part second part with Caf") + "\xC3\xA9";
            Check(events[0].description == expected,
                  "split description concatenates Description_firstpart + Description and decodes CP1252");
            Check(events[0].options.size() == 1 && events[0].options[0].rawIndex == 3 &&
                      events[0].options[0].text == "All filtered fallback",
                  "the all-filtered fallback option keeps its last raw index");
        }
    }

    // ---- live narrative shape: lowercase stored names, split decorative title + full description ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 24;
        spec.kind = 2;
        spec.scriptId = "events/tont_kitsune_events.txt";
        spec.eventId = 223;
        spec.split = true;
        spec.decorative = "U";
        spec.title = "nusual Shrine";
        spec.firstPart = "Today, when inspecting my demesne ";
        spec.description =
            "I found a small shrine to a forgotten god, and the villagers asked "
            "what should be done about Caf\xE9's offering.";
        spec.hasCharacter = true;
        spec.characterId = 82060;
        spec.characterName = "Ranulf";
        spec.options.push_back({0, "Come closer and take a look"});
        spec.options.push_back({1, "Destroy it!"});
        spec.options.push_back({2, "Leave this place"});
        scene.Build({spec});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "narrative split window with lowercase stored names is listed");
        if (events.size() == 1) {
            Check(events[0].title == "Unusual Shrine",
                  "lowercase stored 'title' + 'decorative_letter' reads the drawn title");
            const std::string expected =
                std::string("Today, when inspecting my demesne I found a small shrine to a "
                            "forgotten god, and the villagers asked what should be done about Caf") +
                "\xC3\xA9's offering.";
            Check(events[0].description == expected,
                  "lowercase stored 'description' + 'description_firstpart' reads the full "
                  "description with CP1252 decoding");
            Check(events[0].options.size() == 3 && events[0].options[0].rawIndex == 0 &&
                      events[0].options[2].rawIndex == 2 &&
                      events[0].options[2].text == "Leave this place",
                  "narrative options keep display order, raw indices and labels");
        }
    }

    // ---- identical first two title characters (ASCII and CP1252) keep both ----
    {
        TestScene scene;
        WindowSpec ascii;
        ascii.serial = 22;
        ascii.scriptId = "ns.22";
        ascii.eventId = 1000022;
        ascii.split = true;
        ascii.decorative = "A";
        ascii.title = "A Title";
        ascii.description = "Body";
        WindowSpec nonAscii;
        nonAscii.serial = 23;
        nonAscii.scriptId = "ns.23";
        nonAscii.eventId = 1000023;
        nonAscii.split = true;
        nonAscii.decorative = "\xE9";
        nonAscii.title = "\xE9 Title";
        nonAscii.description = "Body";
        scene.Build({ascii, nonAscii});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 2,
              "duplicate-first-character split windows are listed");
        if (events.size() == 2) {
            Check(events[0].title == "AA Title",
                  "a title whose first two characters are equal keeps both (decorative + Title)");
            Check(events[1].title == std::string("\xC3\xA9\xC3\xA9 Title"),
                  "non-ASCII equal first characters also keep both after CP1252 decoding");
        }
    }

    // ---- provider caps: the 4096-byte string clamp truncates, >32 windows fails closed ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 91;
        spec.title = "T";
        spec.description = std::string(5000, 'x');
        scene.Build({spec});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "a window with a >4096-byte text is listed");
        if (events.size() == 1) {
            Check(events[0].description.size() == 4096 &&
                      events[0].description.find_first_not_of('x') == std::string::npos,
                  "a rendered string longer than 4096 bytes is clamped to 4096 bytes");
        }
    }
    {
        TestScene scene;
        std::vector<WindowSpec> specs;
        for (int index = 0; index < 33; ++index) {
            WindowSpec spec;
            spec.serial = 200 + index;
            spec.scriptId = "ns." + std::to_string(200 + index);
            spec.eventId = 1000200 + index;
            specs.push_back(spec);
        }
        scene.Build(specs);
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsUnavailable,
              "more than 32 displayed windows fails closed as unavailable");
        Check(CountActiveLog("more than 32 displayed event windows") == 1,
              "the 32-window cap logs one line");
    }

    // ---- missing text elements are safe; no options; province marker without marker omitted ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 31;
        spec.omitTitleElement = true;
        spec.omitDescriptionElement = true;
        spec.provinceMarker = 0;
        spec.provinceRaw = 5;
        scene.Build({spec});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "a window with missing text elements is still listed");
        if (events.size() == 1) {
            Check(events[0].title.empty() && events[0].description.empty(),
                  "missing title/description elements read as empty strings");
            Check(events[0].provinceId == -1, "a context without the province marker omits province");
        }
    }

    // ---- stale tokens: window disappears, replacement gets a new token, consumed token ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 41;
        spec.scriptId = "ns.9";
        spec.eventId = 1000009;
        spec.title = "Stale title";
        spec.options.push_back({0, "Go"});
        scene.Build({spec});
        UseScene(scene);

        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "stale-test window is listed");
        const std::string token = FindToken(events, 0);
        Check(!token.empty(), "stale-test token is present");

        // The window stops waiting for a choice: the old token is stale and never selects.
        Put<unsigned char>(scene.built[0].window->data, 0x168, 0);
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.empty(),
              "a window that is no longer ready is not listed");
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceStale,
              "choosing a disappeared window answers stale");
        Check(act_allocateCalls == 0 && act_createCalls == 0 && act_enqueueCalls == 0,
              "a stale choice never reaches the engine selection path");
        Check(CountActiveLog("unknown or stale event id") == 1,
              "a stale choice writes one log line");

        // A replacement window at the same address with a new serial gets a new token.
        Put<unsigned char>(scene.built[0].window->data, 0x168, 1);
        Put<int>(scene.built[0].window->data, 0x760, 42);
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "the replacement window is listed");
        const std::string replaced = FindToken(events, 0);
        Check(!replaced.empty() && replaced != token,
              "a replacement window gets a fresh token even at the same heap address");
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceStale,
              "the old window's token stays stale");
    }
    {
        // A world/idler generation change invalidates every token.
        TestScene scene;
        WindowSpec spec;
        spec.serial = 51;
        spec.options.push_back({0, "Go"});
        scene.Build({spec});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "generation-test window is listed");
        const std::string token = FindToken(events, 0);
        TestScene other;
        other.Build({});
        act_fakeWorld = &other.world;
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceStale,
              "a changed world makes the old token stale");
        Check(act_createCalls == 0, "a stale generation change never selects");
    }

    // ---- selection path arguments, display->raw mapping, range, refusal and fault mapping ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 61;
        spec.scriptId = "ns.10";
        spec.eventId = 1000010;
        spec.options.push_back({2, "Mapped two"});
        spec.options.push_back({5, "Mapped five"});
        scene.Build({spec});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "choice-test window is listed");
        const std::string token = FindToken(events, 0);

        // Out-of-range display indices leave the token alive and touch no engine call.
        Check(ck2net::SelectActiveEventOption(token.c_str(), -1) == ck2net::kActiveChoiceOutOfRange,
              "a negative option index is out of range");
        Check(ck2net::SelectActiveEventOption(token.c_str(), 2) == ck2net::kActiveChoiceOutOfRange,
              "a display option index past the visible list is out of range");
        Check(act_allocateCalls == 0 && act_createCalls == 0 && act_enqueueCalls == 0,
              "an out-of-range option never reaches the engine");

        // Success: display index 1 maps to raw option 5, with the live event/context/serial.
        const unsigned char selected = ck2net::SelectActiveEventOption(token.c_str(), 1);
        Check(selected == ck2net::kActiveChoiceSelected, "a valid choice is selected");
        Check(act_allocateCalls == 1 && act_createCalls == 1 && act_enqueueCalls == 1,
              "the click path runs allocate -> createCommand -> enqueue once each");
        Check(act_lastCreateEvent == scene.built[0].event->data, "createCommand gets the window's event");
        Check(act_lastCreateContext ==
                  static_cast<unsigned char*>(scene.built[0].window->data) + 0x60,
              "createCommand gets the embedded context at window+0x60");
        Check(act_lastCreateRaw == 5, "the display index maps to the raw option index from the name");
        Check(act_lastCreateSerial == 61, "createCommand gets the window instance serial");
        Check(act_lastSessionGuiManager == &scene.guiManager &&
                  act_lastEnqueueSession == act_fakeSession,
              "the session comes from the gui manager's vtable slot 0xe0 and is handed the command");
        Check(act_lastEnqueueCommand == act_lastAllocated && act_destroyCalls == 0,
              "the enqueued command is the allocated one and is not destroyed after hand-off");
        Check(CountActiveLog("selected option 1 (raw 5)") == 1,
              "a successful selection logs one line with display and raw indices");
        Check(Get<unsigned char>(scene.built[0].window->data, 0x168) == 0,
              "the click replay clears window+0x168 so the engine GUI tick dismisses the window");
        Check(ck2net::ActiveEventWaitState() == 1,
              "the event-wait counter stays positive until the engine destroys the window");
        SimulateEngineGuiTick(scene);
        Check(Get<void*>(&scene.guiManager, 0x330) == nullptr,
              "the engine GUI tick unlinks the dismissed window from gui_mgr+0x330");
        Check(ck2net::ActiveEventWaitState() == 0,
              "the window destructor decrements the counter and clears the event-wait state");

        // The consumed token is stale: a duplicate POST never selects again.
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.empty(),
              "a consumed window is no longer listed");
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceStale,
              "a consumed token answers stale");
        Check(act_createCalls == 1 && act_enqueueCalls == 1,
              "a duplicate choice after success never reaches the engine");
    }
    // ---- chained/next event: dismissed window leaves the list and the next window is active ----
    {
        TestScene scene;
        WindowSpec first;
        first.serial = 65;
        first.scriptId = "ns.first";
        first.eventId = 1000065;
        first.title = "First";
        first.description = "First body";
        first.options.push_back({0, "Go"});
        WindowSpec chained;
        chained.serial = 66;
        chained.scriptId = "ns.chained";
        chained.eventId = 1000066;
        chained.title = "Chained";
        chained.description = "Chained body";
        chained.options.push_back({0, "Leave"});
        scene.Build({first, chained});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 2,
              "queued first and chained windows are both listed");
        const std::string firstToken = events.size() == 2 ? events[0].token : std::string();
        const std::string chainedToken = events.size() == 2 ? events[1].token : std::string();
        Check(ck2net::SelectActiveEventOption(firstToken.c_str(), 0) ==
                  ck2net::kActiveChoiceSelected,
              "the first window's option is selected");
        SimulateEngineGuiTick(scene);
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "after the GUI tick only the chained window remains displayed");
        if (events.size() == 1) {
            Check(events[0].title == "Chained" && events[0].description == "Chained body",
                  "the chained window's rendered text is read");
            Check(events[0].token == chainedToken && events[0].token != firstToken,
                  "the chained window keeps its own token distinct from the dismissed one");
        }
        Check(ck2net::ActiveEventWaitState() == 1,
              "the chained window keeps the event-wait state true");
        Check(ck2net::SelectActiveEventOption(firstToken.c_str(), 0) ==
                  ck2net::kActiveChoiceStale,
              "the dismissed first token is stale after the chained event replaces it");
    }

    {
        // Engine faults/refusals map to the engine status.
        TestScene scene;
        WindowSpec spec;
        spec.serial = 71;
        spec.options.push_back({0, "Only"});
        scene.Build({spec});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        ReadEvents(events);
        const std::string token = FindToken(events, 0);

        std::string faultToken = token;
        auto freshToken = [&]() {
            // The failed selection consumed the token; let the live window disappear for one
            // read (pruning the consumed entry) and come back, giving a new token as the engine
            // would on a redrawn event.
            Put<unsigned char>(scene.built[0].window->data, 0x168, 0);
            events.clear();
            ReadEvents(events);
            Put<unsigned char>(scene.built[0].window->data, 0x168, 1);
            Put<int>(scene.built[0].window->data, 0x760,
                     Get<int>(scene.built[0].window->data, 0x760) + 1);
            events.clear();
            ReadEvents(events);
            faultToken = FindToken(events, 0);
        };

        act_failAllocateNull = true;
        Check(ck2net::SelectActiveEventOption(faultToken.c_str(), 0) == ck2net::kActiveChoiceEngine,
              "a null command allocation answers engine unavailable");
        act_failAllocateNull = false;
        freshToken();

        // A fault inside the command builder is caught by SEH and answers engine unavailable.
        act_faultCreate = true;
        Check(ck2net::SelectActiveEventOption(faultToken.c_str(), 0) == ck2net::kActiveChoiceEngine,
              "a fault in createCommand maps to engine unavailable");
        act_faultCreate = false;
        freshToken();

        // A command refused before hand-off is destroyed; a session-null case does this.
        act_fakeSession = nullptr;
        act_enqueueCalls = 0;
        const int destroysBefore = act_destroyCalls;
        Check(ck2net::SelectActiveEventOption(faultToken.c_str(), 0) == ck2net::kActiveChoiceEngine,
              "a null session refuses the command");
        Check(act_enqueueCalls == 0 && act_destroyCalls == destroysBefore + 1,
              "a refused command is destroyed through its own slot 0 and never enqueued");
        SetSessionGate(0, 1, 0);
        freshToken();

        // FUN_140C3AE70's session gate (0x140C3AE70#L10-L22): refusal iff session+0x5d == 0 &&
        // (session+0x392 == 0 || session+0x3f0 != 0); the pre-check destroys the fresh command and
        // answers 503 instead of a false 200.
        SetSessionGate(0, 0, 0);
        act_enqueueCalls = 0;
        const int gateDestroysBefore = act_destroyCalls;
        Check(ck2net::SelectActiveEventOption(faultToken.c_str(), 0) == ck2net::kActiveChoiceEngine,
              "the session gate (0x392 == 0) refuses the choice as engine unavailable");
        Check(act_enqueueCalls == 0 && act_destroyCalls == gateDestroysBefore + 1,
              "a session-gate-refused command is destroyed and never handed to FUN_140C3AE70");
        freshToken();

        SetSessionGate(0, 1, 1);
        act_enqueueCalls = 0;
        const int gateDestroys2 = act_destroyCalls;
        Check(ck2net::SelectActiveEventOption(faultToken.c_str(), 0) == ck2net::kActiveChoiceEngine,
              "the session gate (0x3f0 != 0) refuses the choice as engine unavailable");
        Check(act_enqueueCalls == 0 && act_destroyCalls == gateDestroys2 + 1,
              "the second gate branch also destroys the command before hand-off");
        freshToken();

        // 0x5d != 0 skips both gate clauses, so the command is handed off and selected.
        SetSessionGate(1, 0, 1);
        act_enqueueCalls = 0;
        Check(ck2net::SelectActiveEventOption(faultToken.c_str(), 0) == ck2net::kActiveChoiceSelected,
              "a session with 0x5d != 0 bypasses the refusal clauses");
        Check(act_enqueueCalls == 1, "the bypassed gate hands the command off");
        SetSessionGate(0, 1, 0);
        freshToken();

        // A fault inside the enqueue call maps to engine unavailable.
        act_faultEnqueue = true;
        Check(ck2net::SelectActiveEventOption(faultToken.c_str(), 0) == ck2net::kActiveChoiceEngine,
              "a fault in enqueueCommand maps to engine unavailable");
        act_faultEnqueue = false;
    }

    // ---- phase and availability mapping; buffer-too-small; event-wait helper ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.options.push_back({0, "Only"});
        scene.Build({spec});
        UseScene(scene, 1);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsLauncher,
              "launcher phase maps to status 1");
        Check(ck2net::SelectActiveEventOption("e1-1", 0) == ck2net::kActiveChoiceLauncher,
              "choice in the launcher maps to status 1");
        act_fakePhase = 2;
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsMainMenu,
              "mainMenu phase maps to status 2");
        Check(ck2net::SelectActiveEventOption("e1-1", 0) == ck2net::kActiveChoiceMainMenu,
              "choice in mainMenu maps to status 2");
        act_fakePhase = 0;
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsPhaseUnknown,
              "unknown phase maps to status 3");
        Check(ck2net::SelectActiveEventOption("e1-1", 0) == ck2net::kActiveChoicePhaseUnknown,
              "choice with unknown phase maps to status 3");

        act_fakePhase = 3;
        int required = 0;
        int count = 0;
        Check(ck2net::ReadActiveEvents(nullptr, 0, &required, &count) ==
                  ck2net::kActiveEventsBufferTooSmall,
              "a null buffer asks for the required size");
        Check(required > 16 && count == 1, "the size request reports the event count and bytes");
        std::vector<unsigned char> exact(static_cast<std::size_t>(required));
        int written = 0;
        Check(ck2net::ReadActiveEvents(exact.data(), required, &written, &count) ==
                  ck2net::kActiveEventsOk &&
                  written <= required,
              "an exact-size buffer succeeds");
        Check(ck2net::ActiveEventWaitState() == 1,
              "a live waiting event reports the event-wait state");
        Put<unsigned char>(scene.built[0].window->data, 0x168, 0);
        SimulateEngineGuiTick(scene);
        Check(ck2net::ActiveEventWaitState() == 0,
              "no waiting event reports no event wait in game");
        act_fakePhase = 1;
        Check(ck2net::ActiveEventWaitState() == -1,
              "outside inGame the event-wait state is unknown");

        ck2net::SetActiveEventRuntime(nullptr);
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsUnavailable,
              "an unconfigured runtime answers unavailable for reads");
        act_fakePhase = 3;
        Check(ck2net::SelectActiveEventOption("e1-1", 0) == ck2net::kActiveChoiceEngine,
              "an unconfigured runtime answers engine unavailable for selection");
    }

    // ---- engine event-wait stop matrix: counter idler+0x16c8, single-player byte idler+0x328,
    // valid player (world+0x3f0), increment on build and decrement on window destruction ----
    {
        TestScene empty;
        empty.Build({});
        UseScene(empty);
        Check(ck2net::ActiveEventWaitState() == 0,
              "no event window: engine event-wait count 0 reports no event wait");

        TestScene scene;
        WindowSpec first;
        first.serial = 91;
        first.options.push_back({0, "One"});
        WindowSpec second;
        second.serial = 92;
        second.options.push_back({0, "Two"});
        scene.Build({first, second});
        UseScene(scene);
        Check(Get<int>(scene.idler.data, 0x16c8) == 2,
              "two displayed windows set the engine event-wait counter to 2");
        Check(ck2net::ActiveEventWaitState() == 1,
              "waiting windows with single-player and a valid player report event wait");

        Put<unsigned char>(scene.built[0].window->data, 0x168, 0);
        Check(ck2net::ActiveEventWaitState() == 1,
              "a dismissed window still counts until its destructor decrements the counter");
        SimulateEngineGuiTick(scene);
        Check(Get<int>(scene.idler.data, 0x16c8) == 1 &&
                  ck2net::ActiveEventWaitState() == 1,
              "destroying one window leaves the second waiting and event wait true");
        Put<unsigned char>(scene.built[1].window->data, 0x168, 0);
        SimulateEngineGuiTick(scene);
        Check(Get<int>(scene.idler.data, 0x16c8) == 0 &&
                  ck2net::ActiveEventWaitState() == 0,
              "after all windows are destroyed the counter is 0 and event wait is false");

        Put<int>(scene.idler.data, 0x16c8, 1);
        Put<unsigned char>(scene.idler.data, 0x328, 1);
        Check(ck2net::ActiveEventWaitState() == 0,
              "multiplayer (idler+0x328 != 0) does not use the single-player event-wait stop");
        Put<unsigned char>(scene.idler.data, 0x328, 0);

        Put<void*>(&scene.world, 0x3f0, nullptr);
        Check(ck2net::ActiveEventWaitState() == 0,
              "no active player means the engine time-stop flag is false");
        Put<void*>(&scene.world, 0x3f0, &scene.player);
        Put<unsigned char>(scene.player.data, 0x1e9, 0);
        Check(ck2net::ActiveEventWaitState() == 0,
              "an invalid active player means the engine time-stop flag is false");
        Put<unsigned char>(scene.player.data, 0x1e9, 2);

        Put<int>(scene.idler.data, 0x16c8, 0);
        Check(ck2net::ActiveEventWaitState() == 0,
              "counter 0 with a valid player reports no event wait");
        Put<int>(scene.idler.data, 0x16c8, 1);
        Check(ck2net::ActiveEventWaitState() == 1,
              "counter > 0 with single-player and a valid player reports event wait");

        void* savedIdler = act_fakeIdler;
        act_fakeIdler = reinterpret_cast<void*>(0x10);
        Check(ck2net::ActiveEventWaitState() == -1,
              "an unreadable idler cell makes the event-wait state unknown");
        act_fakeIdler = savedIdler;
        ck2net::SetActiveEventRuntime(nullptr);
        Check(ck2net::ActiveEventWaitState() == -1,
              "no active-event runtime makes the event-wait state unknown");
    }

    // ---- zero-option message event windows expose the drawn Message_Ok default button ----
    {
        TestScene scene;
        WindowSpec letter;
        letter.serial = 101;
        letter.kind = 3;  // EventWindowLetter
        letter.scriptId = "events/on_action_events.txt";
        letter.eventId = 11;
        letter.title = "UI Missing Text";
        letter.description = "Dear son,\nPeace be with you. I have been appointed as your Regent.";
        letter.addMessageOk = true;
        letter.messageOkLabel = "Continue";
        WindowSpec character;
        character.serial = 102;
        character.kind = 0;  // EventWindowCharacter
        character.scriptId = "events/on_action_events.txt";
        character.eventId = 19;
        character.title = "UI Missing Text";
        character.description = " You have a new Heir. If your character dies now you will play as ";
        character.addMessageOk = true;
        character.messageOkLabel = "Ok";
        scene.Build({letter, character});
        UseScene(scene);

        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 2,
              "zero-option message windows (letter + character) are listed");
        if (events.size() == 2) {
            Check(events[0].options.size() == 1 && events[0].options[0].displayIndex == 0 &&
                      events[0].options[0].rawIndex == -1 &&
                      events[0].options[0].text == "Continue",
                  "the letter window exposes its drawn Message_Ok label as option 0");
            Check(events[1].options.size() == 1 && events[1].options[0].rawIndex == -1 &&
                      events[1].options[0].text == "Ok",
                  "the character window exposes its drawn Message_Ok label as option 0");
            Check(events[0].token != events[1].token,
                  "the two default-button windows get distinct tokens");
        }
        const std::string letterToken = FindToken(events, 0);
        const std::string characterToken = FindToken(events, 1);

        Check(ck2net::SelectActiveEventOption(letterToken.c_str(), 1) ==
                  ck2net::kActiveChoiceOutOfRange,
              "option 1 past the single default choice is out of range");
        Check(act_messageOkCalls == 0, "an out-of-range default choice touches no engine callback");
        Check(ck2net::SelectActiveEventOption(letterToken.c_str(), -1) ==
                  ck2net::kActiveChoiceOutOfRange,
              "a negative default choice index is out of range");

        Check(ck2net::SelectActiveEventOption(letterToken.c_str(), 0) ==
                  ck2net::kActiveChoiceSelected,
              "the letter default choice is selected");
        Check(act_messageOkCalls == 1 &&
                  act_lastMessageOkWindow == scene.built[0].window->data,
              "the Message_Ok callback runs once with the letter event window");
        Check(act_allocateCalls == 0 && act_createCalls == 0 && act_enqueueCalls == 0,
              "the default choice never runs the scripted option command path");
        Check(Get<unsigned char>(scene.built[0].window->data, 0x168) == 0,
              "the Message_Ok callback clears window+0x168 so the GUI tick dismisses the window");
        Check(CountActiveLog("selected default button option 0 (message ok)") == 1,
              "the default message choice logs one line");
        Check(ck2net::ActiveEventWaitState() == 1,
              "the event-wait counter stays positive until the GUI tick destroys the window");
        SimulateEngineGuiTick(scene);
        Check(Get<int>(scene.idler.data, 0x16c8) == 1 &&
                  ck2net::ActiveEventWaitState() == 1,
              "the GUI tick removes the dismissed letter window and decrements the counter");
        ReadEvents(events);
        Check(events.size() == 1 && events[0].token == characterToken &&
                  events[0].title == "UI Missing Text",
              "only the character default-button window remains listed after the tick");
        Check(ck2net::SelectActiveEventOption(letterToken.c_str(), 0) ==
                  ck2net::kActiveChoiceStale,
              "the answered default-button token is stale");
        Check(act_messageOkCalls == 1, "a stale default-button retry never runs the callback again");

        Check(ck2net::SelectActiveEventOption(characterToken.c_str(), 0) ==
                  ck2net::kActiveChoiceSelected,
              "the character default choice is selected");
        Check(act_messageOkCalls == 2 &&
                  act_lastMessageOkWindow == scene.built[1].window->data,
              "the Message_Ok callback runs once with the character event window");
        Check(ck2net::SelectActiveEventOption(characterToken.c_str(), 0) ==
                  ck2net::kActiveChoiceStale,
              "a duplicate default-button choice is stale (no double execution)");
        Check(act_messageOkCalls == 2, "the duplicate choice never runs a second callback");
        SimulateEngineGuiTick(scene);
        Check(Get<int>(scene.idler.data, 0x16c8) == 0 &&
                  ck2net::ActiveEventWaitState() == 0,
              "after both default-button windows are ticked off the event-wait counter is 0");
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.empty(),
              "no default-button windows remain after dismissal");
    }

    // ---- plain zero-option windows without a drawn default button keep options:[] ----
    {
        TestScene scene;
        WindowSpec hidden;
        hidden.serial = 111;
        hidden.addMessageOk = true;
        hidden.messageOkVisible = false;
        hidden.messageOkLabel = "Ok";
        WindowSpec hiddenByCode;
        hiddenByCode.serial = 112;
        hiddenByCode.addMessageOk = true;
        hiddenByCode.messageOkHiddenByCode = true;
        hiddenByCode.messageOkLabel = "Ok";
        WindowSpec scripted;
        scripted.serial = 113;
        scripted.options.push_back({2, "Mapped two"});
        scripted.addMessageOk = true;
        scripted.messageOkVisible = true;
        scripted.messageOkLabel = "Ignore";
        scene.Build({hidden, hiddenByCode, scripted});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 3,
              "hidden-button, hidden-by-code and scripted windows are listed");
        if (events.size() == 3) {
            Check(events[0].options.empty(),
                  "a zero-option window whose Message_Ok is not visible keeps options:[]");
            Check(events[1].options.empty(),
                  "a zero-option window with Message_Ok hidden-by-code (builder hide) keeps options:[]");
            Check(events[2].options.size() == 1 && events[2].options[0].rawIndex == 2 &&
                      events[2].options[0].text == "Mapped two",
                  "scripted options win when both option buttons and Message_Ok exist");
        }
    }

    // ---- default label fallback when the button text object/string is unreadable ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 121;
        spec.addMessageOk = true;
        spec.messageOkHasTextObject = false;
        spec.messageOkLabel = "";
        WindowSpec copied;
        copied.serial = 122;
        copied.addMessageOk = true;
        copied.messageOkHasTextObject = false;
        copied.messageOkLabel = "Copied label";
        scene.Build({spec, copied});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 2,
              "default-button windows with empty/copied button text are still listed");
        if (events.size() == 2) {
            Check(events[0].options.size() == 1 && events[0].options[0].rawIndex == -1 &&
                      events[0].options[0].text == "OK",
                  "an unreadable live label falls back to the documented gui default label");
            Check(events[1].options.size() == 1 && events[1].options[0].rawIndex == -1 &&
                      events[1].options[0].text == "Copied label",
                  "with no button text object the label comes from the button+0x108 copy");
        }
    }

    // ---- default-button engine fault maps to engine unavailable and consumes the token ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 131;
        spec.addMessageOk = true;
        spec.messageOkLabel = "Ok";
        scene.Build({spec});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        ReadEvents(events);
        const std::string token = FindToken(events, 0);
        act_faultMessageOk = true;
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceEngine,
              "a fault in the Message_Ok callback maps to engine unavailable");
        Check(act_messageOkCalls == 1, "the faulting callback ran once");
        Check(CountActiveLog("engine refused or faulted the default button") == 1,
              "the default-button fault logs one line");
        act_faultMessageOk = false;
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceStale,
              "the failed default-button token is consumed and never retried");
        Check(act_messageOkCalls == 1, "the consumed token never reruns the callback");
    }

    // ---- succession dialog ("So be it"): non-event default-button window ----
    {
        TestScene scene;
        scene.successionVisible = true;
        scene.successionTitle = "Succession";
        scene.successionDescription = "Comte Ranulf has given up the ghost.";
        scene.proceedLabel = "So be it";
        WindowSpec letter;
        letter.serial = 141;
        letter.kind = 3;
        letter.scriptId = "events/on_action_events.txt";
        letter.eventId = 11;
        letter.title = "UI Missing Text";
        letter.description = "Dear son,\nPeace be with you. I have been appointed as your Regent.";
        letter.addMessageOk = true;
        letter.messageOkLabel = "Ok";
        WindowSpec character;
        character.serial = 142;
        character.kind = 0;
        character.scriptId = "events/on_action_events.txt";
        character.eventId = 19;
        character.title = "UI Missing Text";
        character.description = " You have a new Heir.";
        character.addMessageOk = true;
        character.messageOkLabel = "Ok";
        scene.Build({letter, character});
        UseScene(scene);
        Check(Get<int>(scene.idler.data, 0x16c8) == 3,
              "two message windows plus the visible succession dialog count 3");

        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 3,
              "the two message windows and the succession dialog are all listed");
        if (events.size() == 3) {
            const ParsedEvent& succession = events[2];
            Check(!succession.hasEventName && succession.eventId == -1 &&
                      succession.kind == -1 && succession.variant == -1,
                  "the succession dialog entry carries no event identity, kind or variant");
            Check(succession.title == "Succession" &&
                      succession.description == "Comte Ranulf has given up the ghost.",
                  "the succession dialog title/description come from its rendered text elements");
            Check(succession.options.size() == 1 &&
                      succession.options[0].displayIndex == 0 &&
                      succession.options[0].rawIndex == -1 &&
                      succession.options[0].text == "So be it",
                  "the succession dialog exposes the drawn proceed_button label as option 0");
        }
        const std::string letterToken = FindToken(events, 0);
        const std::string characterToken = FindToken(events, 1);
        const std::string successionToken = FindToken(events, 2);

        Check(ck2net::SelectActiveEventOption(successionToken.c_str(), 1) ==
                  ck2net::kActiveChoiceOutOfRange,
              "option 1 past the succession default choice is out of range");
        Check(act_successionProceedCalls == 0, "an out-of-range succession choice touches no engine");
        Check(ck2net::SelectActiveEventOption(successionToken.c_str(), 0) ==
                  ck2net::kActiveChoiceSelected,
              "the succession default choice is selected");
        Check(act_successionProceedCalls == 1 &&
                  act_lastSuccessionView == scene.successionView->data,
              "the succession view vtable slot 3 runs once with the live view object");
        Check((Get<unsigned char>(scene.successionGui->data, 0x85) & 0x04) == 0,
              "the succession proceed action hides the drawn succession window");
        Check(Get<int>(scene.idler.data, 0x16c8) == 2,
              "the succession proceed action decrements the event-wait counter immediately");
        Check(CountActiveLog("selected default button option 0 (succession proceed)") == 1,
              "the succession default choice logs one line");
        Check(ck2net::SelectActiveEventOption(successionToken.c_str(), 0) ==
                  ck2net::kActiveChoiceStale,
              "a duplicate succession choice is stale");
        Check(act_successionProceedCalls == 1,
              "the duplicate succession choice never runs the proceed action twice");
        ReadEvents(events);
        Check(events.size() == 2, "the hidden succession dialog is no longer listed");

        Check(ck2net::SelectActiveEventOption(letterToken.c_str(), 0) ==
                  ck2net::kActiveChoiceSelected &&
                  ck2net::SelectActiveEventOption(characterToken.c_str(), 0) ==
                      ck2net::kActiveChoiceSelected,
              "both live message windows answer through their default choice");
        SimulateEngineGuiTick(scene);
        Check(Get<int>(scene.idler.data, 0x16c8) == 0 &&
                  ck2net::ActiveEventWaitState() == 0,
              "after the message windows are ticked off the event-wait state clears");
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.empty(),
              "the session has no displayed default-button windows left");
    }

    // ---- succession dialog hidden or missing its proceed button is not listed ----
    {
        TestScene scene;
        scene.successionVisible = true;
        scene.proceedVisible = false;
        scene.Build({});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.empty(),
              "a succession dialog whose proceed_button is not drawn is not listed");
    }
    {
        TestScene scene;
        scene.successionVisible = true;
        scene.Build({});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "a visible succession dialog is listed");
        const std::string token = FindToken(events, 0);
        Put<unsigned char>(scene.successionGui->data, 0x85, 0);
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.empty(),
              "a hidden succession dialog disappears from the list");
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceStale,
              "a token for the hidden succession dialog is stale");
    }
    // ---- succession re-show before any hidden GET gets a fresh usable token ----
    {
        TestScene scene;
        scene.successionVisible = true;
        scene.Build({});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "the first succession showing is listed");
        const std::string firstToken = FindToken(events, 0);
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1 &&
                  FindToken(events, 0) == firstToken,
              "same-showing GETs keep the same succession token");
        Check(ck2net::SelectActiveEventOption(firstToken.c_str(), 0) ==
                  ck2net::kActiveChoiceSelected,
              "the first succession showing is answered");
        Check(act_successionProceedCalls == 1 &&
                  (Get<unsigned char>(scene.successionGui->data, 0x85) & 0x04) == 0,
              "the proceed action hides the first showing");
        // The engine re-shows the same persistent view (0x140A2F7F0): visible bit set and the
        // event-wait counter incremented again, with NO GET while the window was hidden.
        Put<unsigned char>(scene.successionGui->data, 0x85, 0x04);
        Put<int>(scene.idler.data, 0x16c8, 1);
        events.clear();
        Check(ReadEvents(events) == ck2net::kActiveEventsOk && events.size() == 1,
              "a re-shown succession dialog is listed without an intervening hidden GET");
        const std::string secondToken = FindToken(events, 0);
        Check(!secondToken.empty() && secondToken != firstToken,
              "the re-shown succession dialog gets a fresh token (not the consumed one)");
        Check(events.size() == 1 && events[0].options.size() == 1 &&
                  events[0].options[0].text == "So be it",
              "the re-shown succession entry still exposes its drawn default choice");
        Check(ck2net::SelectActiveEventOption(firstToken.c_str(), 0) ==
                  ck2net::kActiveChoiceStale,
              "the previous showing's token stays stale after re-show");
        Check(act_successionProceedCalls == 1,
              "the stale previous-showing token never runs the proceed action");
        Check(ck2net::SelectActiveEventOption(secondToken.c_str(), 0) ==
                  ck2net::kActiveChoiceSelected,
              "the re-shown succession dialog's fresh token is usable");
        Check(act_successionProceedCalls == 2, "the second showing's proceed action ran once");
        Check(ck2net::SelectActiveEventOption(secondToken.c_str(), 0) ==
                  ck2net::kActiveChoiceStale,
              "the second showing's token is stale after answering");
        Check(act_successionProceedCalls == 2,
              "the second showing's duplicate choice never runs the proceed action again");
    }
    {
        TestScene scene;
        scene.successionVisible = true;
        scene.Build({});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        ReadEvents(events);
        const std::string token = FindToken(events, 0);
        act_faultSuccessionProceed = true;
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceEngine,
              "a fault in the succession proceed action maps to engine unavailable");
        Check(act_successionProceedCalls == 1, "the faulting succession action ran once");
        act_faultSuccessionProceed = false;
    }

    // A world pointer change also bumps the generation: the old token is stale.
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 81;
        spec.options.push_back({0, "Go"});
        scene.Build({spec});
        UseScene(scene);
        std::vector<ParsedEvent> events;
        ReadEvents(events);
        const std::string token = FindToken(events, 0);
        TestScene other;
        other.Build({});
        act_fakeWorld = &other.world;
        Put<void*>(&other.guiManager, 0x00, &act_fakeGuiVtable[0]);
        Check(ck2net::SelectActiveEventOption(token.c_str(), 0) == ck2net::kActiveChoiceStale,
              "a new world pointer invalidates the old token");
        Check(act_createCalls == 0, "a new world never selects on the old event");
    }

    ck2net::SetActiveEventRuntime(nullptr);
    ck2net::ResetActiveEventState();
}

void RunActiveEventTooltipTests() {
    std::printf("\n[active events: option tooltips]\n");

    // ---- GET /game/events/active?tooltips=1: per-option tooltip lines, context restore ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 201;
        spec.scriptId = "casgar.4";
        spec.eventId = 4000004;
        spec.options.push_back({0, "Use pond"});
        spec.options.push_back({1, "Leave"});
        spec.options.push_back({2, "Long"});
        scene.Build({spec});
        UseScene(scene);
        act_tooltipTexts.resize(4);
        act_tooltipTexts[0] = "Make the pond mad at once";
        act_tooltipTexts[1] = "";
        act_tooltipTexts[2] =
            std::string("  A very long custom tooltip line with a trailing newline that runs past "
                        "the small string buffer and carries Caf") +
            static_cast<char>(0xE9) + " text\n";
        unsigned char* context = scene.built[0].window->data + 0x60;
        Put<int>(context, 0xc8, 111);
        Put<int>(context, 0xcc, 222);
        Put<int>(context, 0xd0, 50);
        Put<unsigned char>(context, 0xd5, 1);

        std::vector<ParsedEvent> lean;
        Check(ReadEvents(lean) == ck2net::kActiveEventsOk && lean.size() == 1,
              "lean active-event read succeeds beside the tooltip builder");
        Check(act_tooltipCalls == 0 && !lean[0].options[0].hasTooltip,
              "the lean read never calls the option tooltip builder");
        Check(Get<int>(context, 0xc8) == 111 && Get<int>(context, 0xd0) == 50,
              "the lean read leaves the event context scratch untouched");

        std::vector<ParsedEvent> events;
        Check(ReadEvents(events, nullptr, nullptr, true) == ck2net::kActiveEventsOk &&
                  events.size() == 1,
              "the tooltips read succeeds with buffer version 2");
        Check(act_tooltipCalls == 3 && act_destroyStringCalls == 3,
              "one tooltip build per scripted option and each engine string is destroyed");
        Check(act_lastTooltipEvent == scene.built[0].event->data &&
                  act_lastTooltipContext == context && act_lastTooltipRawIndex == 2 &&
                  act_lastTooltipContextD0 == 50,
              "the tooltip builder receives event, embedded context and raw option index");
        if (events.size() == 1 && events[0].options.size() == 3) {
            const ParsedOption& firstOption = events[0].options[0];
            const ParsedOption& secondOption = events[0].options[1];
            const ParsedOption& thirdOption = events[0].options[2];
            Check(firstOption.hasTooltip && firstOption.tooltip == "Make the pond mad at once",
                  "a custom_tooltip option returns its one tooltip line");
            Check(secondOption.hasTooltip && secondOption.tooltip.empty(),
                  "a hidden_tooltip option returns the tooltip field as an empty string");
            Check(thirdOption.hasTooltip &&
                      thirdOption.tooltip ==
                          std::string("A very long custom tooltip line with a trailing newline "
                                      "that runs past the small string buffer and carries Caf") +
                              "\xC3\xA9" + " text",
                  "a heap tooltip string is decoded CP1252 -> UTF-8 and trimmed like FUN_140D5CD20");
        }
        Check(Get<int>(context, 0xc8) == 111 && Get<int>(context, 0xcc) == 222 &&
                  Get<int>(context, 0xd0) == 50 && Get<unsigned char>(context, 0xd5) == 1,
              "FUN_1406D0D70 context scratch +0xc8/+0xcc/+0xd0/+0xd5 is restored after every option");

        int required = 0;
        int count = 0;
        Check(ck2net::ReadActiveEventsWithTooltips(nullptr, 0, &required, &count) ==
                  ck2net::kActiveEventsBufferTooSmall && count == 1,
              "the tooltips read reports the required size");
        int leanRequired = 0;
        Check(ck2net::ReadActiveEvents(nullptr, 0, &leanRequired, &count) ==
                  ck2net::kActiveEventsBufferTooSmall,
              "the lean read reports its own required size");
        Check(required > leanRequired, "the tooltip buffer carries the extra tooltip strings");
        std::vector<unsigned char> exact(static_cast<std::size_t>(required));
        int written = 0;
        Check(ck2net::ReadActiveEventsWithTooltips(exact.data(), required, &written, &count) ==
                  ck2net::kActiveEventsOk && written <= required,
              "an exact-size tooltip buffer succeeds");
    }

    // ---- tooltips=1 omits the field for default acknowledgement options ----
    {
        TestScene scene;
        WindowSpec letter;
        letter.serial = 202;
        letter.addMessageOk = true;
        letter.messageOkLabel = "Ok";
        scene.Build({letter});
        UseScene(scene);
        act_tooltipTexts.push_back("unused");
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events, nullptr, nullptr, true) == ck2net::kActiveEventsOk &&
                  events.size() == 1 && events[0].options.size() == 1,
              "a default-button window lists under the tooltips read");
        Check(act_tooltipCalls == 0 && !events[0].options[0].hasTooltip,
              "a default acknowledgement option omits the tooltip and never calls the builder");
    }

    // ---- an unresolved tooltip builder or string destructor fails closed ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 203;
        spec.options.push_back({0, "Only"});
        scene.Build({spec});
        UseScene(scene);
        act_tooltipTexts.push_back("ignored");
        ck2net::ActiveEventRuntime runtime = MakeRuntime();
        runtime.eventOptionTooltip = nullptr;
        ck2net::SetActiveEventRuntime(&runtime);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events, nullptr, nullptr, true) == ck2net::kActiveEventsOk &&
                  events.size() == 1 && events[0].options.size() == 1 &&
                  !events[0].options[0].hasTooltip,
              "an unresolved tooltip builder omits the tooltip field (fail closed)");
        Check(act_tooltipCalls == 0, "an unresolved builder is never called");
        ck2net::ActiveEventRuntime noDestroy = MakeRuntime();
        noDestroy.destroyEngineString = nullptr;
        ck2net::SetActiveEventRuntime(&noDestroy);
        events.clear();
        Check(ReadEvents(events, nullptr, nullptr, true) == ck2net::kActiveEventsOk &&
                  events.size() == 1 && !events[0].options[0].hasTooltip &&
                  act_tooltipCalls == 0,
              "an unresolved string destructor also fails closed without calling the builder");
    }

    // ---- a faulting tooltip builder or destructor omits that option and logs once ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 204;
        spec.options.push_back({0, "Faults"});
        spec.options.push_back({1, "Faults too"});
        scene.Build({spec});
        UseScene(scene);
        act_tooltipTexts.resize(2);
        act_tooltipTexts[0] = "x";
        act_tooltipTexts[1] = "y";
        unsigned char* context = scene.built[0].window->data + 0x60;
        Put<int>(context, 0xc8, 7);
        Put<int>(context, 0xcc, 8);
        Put<int>(context, 0xd0, 9);
        Put<unsigned char>(context, 0xd5, 1);
        ClearActiveLog();
        act_faultTooltip = true;
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events, nullptr, nullptr, true) == ck2net::kActiveEventsOk &&
                  events.size() == 1 && events[0].options.size() == 2 &&
                  !events[0].options[0].hasTooltip && !events[0].options[1].hasTooltip,
              "a faulting tooltip builder omits both tooltips and keeps the list readable");
        Check(act_tooltipCalls == 2 && CountActiveLog("option tooltip builder faulted") == 1,
              "a tooltip builder fault logs one warning for the read");
        Check(Get<int>(context, 0xc8) == 7 && Get<int>(context, 0xcc) == 8 &&
                  Get<int>(context, 0xd0) == 9 && Get<unsigned char>(context, 0xd5) == 1,
              "the context scratch is restored even when the tooltip builder faults");
    }
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 205;
        spec.options.push_back({0, "Only"});
        scene.Build({spec});
        UseScene(scene);
        act_tooltipTexts.push_back("line");
        act_faultDestroyString = true;
        ClearActiveLog();
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events, nullptr, nullptr, true) == ck2net::kActiveEventsOk &&
                  events.size() == 1 && !events[0].options[0].hasTooltip &&
                  CountActiveLog("option tooltip builder faulted") == 1,
              "a faulting string destructor omits the tooltip and logs once");
    }

    // ---- a raw index outside the event's option vector never reaches the builder ----
    {
        TestScene scene;
        WindowSpec spec;
        spec.serial = 206;
        spec.options.push_back({2, "Out of range"});
        scene.Build({spec});
        UseScene(scene);
        act_tooltipTexts.resize(3);
        act_tooltipTexts[2] = "should not be read";
        void* begin = Get<void*>(scene.built[0].event->data, 0x150);
        Put<void*>(scene.built[0].event->data, 0x158,
                   static_cast<unsigned char*>(begin) + 8);
        std::vector<ParsedEvent> events;
        Check(ReadEvents(events, nullptr, nullptr, true) == ck2net::kActiveEventsOk &&
                  events.size() == 1 && !events[0].options[0].hasTooltip && act_tooltipCalls == 0,
              "a raw option index outside the event option vector fails closed without calling "
              "the builder");
    }

    ck2net::SetActiveEventRuntime(nullptr);
    ck2net::ResetActiveEventState();
}

}  // namespace ck2net_test