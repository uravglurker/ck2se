#include "../loader/log_presentation.h"

#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace {

using ck2se::launcher::LogPresenter;
using ck2se::launcher::Theme;

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

bool Contains(const std::wstring& text, const wchar_t* needle) {
    return text.find(needle) != std::wstring::npos;
}

std::wstring Join(const std::vector<std::wstring>& lines) {
    std::wstring out;
    for (const std::wstring& line : lines) {
        out += line;
        out += L"\n";
    }
    return out;
}

std::wstring StripAnsi(const std::wstring& text) {
    std::wstring out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != L'\x1b') {
            out.push_back(text[i]);
            continue;
        }
        if (i + 1 < text.size() && text[i + 1] == L'[') {
            i += 2;
            while (i < text.size() && !(text[i] >= L'@' && text[i] <= L'~')) ++i;
        }
    }
    return out;
}

std::vector<std::wstring> FeedAll(LogPresenter& presenter,
                                  std::initializer_list<const wchar_t*> rawLines) {
    std::vector<std::wstring> out;
    for (const wchar_t* raw : rawLines) {
        const std::vector<std::wstring> lines = presenter.Feed(raw);
        out.insert(out.end(), lines.begin(), lines.end());
    }
    const std::vector<std::wstring> tail = presenter.Finish();
    out.insert(out.end(), tail.begin(), tail.end());
    return out;
}

const std::initializer_list<const wchar_t*> kSample = {
    L"[2026-12-24T14:33:47.291Z] INFO  log opened: C:\\CK2SE\\ck2se\\logs\\CK2SE-2026-12-24-143347.log",
    L"[2026-12-24T14:33:47.308Z] WARN  address library not found - log-only mode",
    L"[2026-12-24T14:33:47.309Z] ERROR save hooks: declined - id 22048 (save serialiser) refused: RefusedNoResolver; the game runs normally and no save event is emitted",
    L"[2026-12-24T14:33:47.310Z] INFO  plugins: core phase: scanning C:\\CK2SE\\plugins (loads and installs hooks before any user-directory wait)",
    L"[2026-12-24T14:33:47.310Z] INFO  plugin 'CK2NET': loading C:\\CK2SE\\plugins\\ck2net.dll",
    L"[2026-12-24T14:33:47.311Z] INFO  plugin 'CK2NET': handle 1, version 0.1.0.0 by CK2SE contributors",
    L"[2026-12-24T14:33:47.314Z] ERROR plugin 'CK2NET': rejected - Load returned false",
    L"[2026-12-24T14:33:47.315Z] INFO  plugin 'wasd_pan': loading C:\\CK2SE\\plugins\\wasd_pan.dll",
    L"[2026-12-24T14:33:47.316Z] INFO  plugin 'wasd_pan': handle 2, version 1.0.0.0 by Example Author",
    L"[2026-12-24T14:33:47.317Z] INFO  plugin 'wasd_pan': Load returned true",
    L"[2026-12-24T14:33:47.318Z] INFO  plugins: core phase complete: 2 candidate(s), 1 loaded, 1 rejected - hooks are installed; nothing has waited for the user directory",
    L"[2026-12-24T14:33:47.320Z] INFO  plugins: mod phase: discovering mod plugins (the phase a user-directory wait delays)",
    L"[2026-12-24T14:33:47.321Z] WARN  plugins: mod 'Anime Portraits': descriptor has no path - skipped",
    L"[2026-12-24T14:33:47.322Z] WARN  plugins: mod 'Anime Portraits 2': descriptor has no path - skipped",
    L"[2026-12-24T14:33:47.324Z] INFO  plugin 'Helper' (mod 'Helper Mod'): loading C:\\mods\\Helper\\ck2se\\plugins\\Helper.dll",
    L"[2026-12-24T14:33:47.325Z] INFO  plugin 'Helper' (mod 'Helper Mod'): handle 3, version 2.1.0.0 by Someone",
    L"[2026-12-24T14:33:47.326Z] ERROR plugin 'Helper' (mod 'Helper Mod'): rejected - requires CK2SE 0.2.0, this core is 0.1.0",
    L"[2026-12-24T14:33:47.327Z] WARN  plugins: mod 'Anime Portraits 3': descriptor has no path - skipped",
    L"[2026-12-24T14:33:47.328Z] WARN  plugins: mod 'Anime Portraits 4': descriptor has no path - skipped",
    L"[2026-12-24T14:33:47.349Z] WARN  plugins: mod 'Anime Portraits 5': descriptor has no path - skipped",
    L"[2026-12-24T14:33:47.350Z] INFO  plugins: 2 loaded, 4 rejected",
    L"[2026-12-24T14:33:47.350Z] INFO  plugins: 0 core, 2 from 2 mod(s)",
    L"not a structured log line",
};

void TestPlainSample() {
    LogPresenter presenter(Theme(false), false);
    const std::wstring text = Join(FeedAll(presenter, kSample));

    Check(text.find(L"\x1b") == std::wstring::npos, "plain output has no escape sequences");
    Check(Contains(text, L"  log opened: C:\\CK2SE\\ck2se\\logs\\CK2SE-2026-12-24-143347.log"),
          "info lines carry the message without a level label");
    Check(Contains(text, L"  address library not found - log-only mode"),
          "warn lines carry the message without a level label");
    Check(Contains(text,
                   L"  save hooks: declined - id 22048 (save serialiser) refused: "
                   L"RefusedNoResolver; the game runs normally and no save event is emitted"),
          "error diagnostics are not hidden or truncated");
    Check(text.find(L"  info ") == std::wstring::npos && text.find(L"  warn ") == std::wstring::npos &&
              text.find(L"  error") == std::wstring::npos,
          "default output has no info/warn/error labels");
    Check(text.find(L"\n\n== Core plugins ==") != std::wstring::npos,
          "a blank line separates a section header from the content before it");
    Check(Contains(text,
                   L"== Core plugins ==  C:\\CK2SE\\plugins  "
                   L"(loads and installs hooks before any user-directory wait)\n\n  [rejected]"),
          "a blank line follows a section header");
    Check(Contains(text, L"reason: Load returned false\n\n  [loaded]"),
          "a blank line separates plugin blocks");
    Check(Contains(text, L"\n\n  summary  2 loaded, 4 rejected"),
          "a blank line separates the summary group from the plugin blocks");
    Check(Contains(text, L"== Core plugins ==  C:\\CK2SE\\plugins"),
          "core phase is a section header naming the directory");
    Check(Contains(text, L"== Mod plugins ==  discovering mod plugins"),
          "mod phase is a section header");
    Check(Contains(text, L"[rejected] CK2NET 0.1.0.0 by CK2SE contributors"),
          "rejected plugin names version and author");
    Check(Contains(text, L"reason: Load returned false"),
          "rejected plugin shows its reason");
    Check(Contains(text, L"[loaded]   wasd_pan 1.0.0.0 by Example Author"),
          "loaded plugin is marked loaded with version and author");
    Check(Contains(text, L"[rejected] Helper (mod 'Helper Mod') 2.1.0.0 by Someone"),
          "mod plugin keeps its mod context");
    Check(Contains(text, L"reason: requires CK2SE 0.2.0, this core is 0.1.0"),
          "mod plugin rejection reason is shown");
    Check(Contains(text, L"3 mod(s) skipped: descriptor has no path - skipped (details in the CK2SE log)"),
          "repeated mod descriptors without a path collapse into one summary line");
    Check(text.find(L"Anime Portraits 2") == std::wstring::npos,
          "collapsed mod warnings do not repeat every mod name");
    Check(Contains(text, L"  summary  2 loaded, 4 rejected"),
          "plugin totals stay in the output");
    Check(Contains(text, L"  summary  0 core, 2 from 2 mod(s)"),
          "core/mod totals stay in the output");
    Check(Contains(text, L"not a structured log line"),
          "an unparsed line passes through unchanged");
    Check(text.find(L"2026-12-24T14:33:47") == std::wstring::npos,
          "timestamps are hidden by default");
}

void TestTimestamps() {
    LogPresenter presenter(Theme(false), true);
    const std::wstring text = Join(FeedAll(presenter, {
        L"[2026-12-24T14:33:47.291Z] INFO  log opened: C:\\CK2SE\\ck2se\\logs\\CK2SE-2026-12-24-143347.log",
        L"[2026-12-24T14:33:47.310Z] INFO  plugin 'CK2NET': loading C:\\CK2SE\\plugins\\ck2net.dll",
        L"[2026-12-24T14:33:47.311Z] INFO  plugin 'CK2NET': handle 1, version 0.1.0.0 by CK2SE contributors",
        L"[2026-12-24T14:33:47.314Z] ERROR plugin 'CK2NET': rejected - Load returned false",
    }));
    Check(Contains(text, L"[2026-12-24T14:33:47.291Z]   info   log opened"),
          "--timestamps shows the raw timestamp and level label on regular lines");
    Check(Contains(text, L"[2026-12-24T14:33:47.314Z]   [rejected] CK2NET"),
          "--timestamps shows the timestamp on plugin outcome lines");
    Check(Contains(text, L"[2026-12-24T14:33:47.314Z]       reason: Load returned false"),
          "--timestamps shows the timestamp on reason detail lines");
}

void TestColor() {
    LogPresenter plain(Theme(false), false);
    const std::wstring plainText = Join(FeedAll(plain, kSample));
    LogPresenter color(Theme(true), false);
    const std::wstring colorText = Join(FeedAll(color, kSample));

    Check(colorText.find(L"\x1b[") != std::wstring::npos, "color output emits ANSI escapes");
    Check(colorText.find(L"\x1b[0m") != std::wstring::npos, "color output resets its attributes");
    Check(Contains(colorText, L"\x1b[1;31m[rejected]\x1b[0m"),
          "rejected status is styled red");
    Check(Contains(colorText, L"\x1b[1;32m[loaded]\x1b[0m"),
          "loaded status is styled green");
    Check(Contains(colorText, L"\x1b[1;33maddress library not found - log-only mode\x1b[0m"),
          "warn message is styled yellow");
    Check(Contains(colorText, L"\x1b[1;31msave hooks: declined"), "error message is styled red");
    Check(Contains(colorText, L"\x1b[1;36mlog opened:\x1b[0m"),
          "info message key is styled bold cyan");
    Check(Contains(colorText, L"\x1b[1;36m== Core plugins ==\x1b[0m"),
          "section header is styled bold cyan");
    Check(Contains(colorText, L"\x1b[1;36mCK2NET\x1b[0m"), "plugin name is styled cyan");
    Check(Contains(colorText, L"\x1b[35m(mod 'Helper Mod')\x1b[0m"),
          "mod context is styled magenta");
    Check(StripAnsi(colorText) == plainText,
          "color changes nothing but the escape attributes");
}

void TestLiveAndGrouping() {
    LogPresenter presenter(Theme(false), false);

    const std::vector<std::wstring> start = presenter.Feed(
        L"[2026-12-24T14:33:47.310Z] INFO  plugin 'CK2NET': loading C:\\CK2SE\\plugins\\ck2net.dll");
    Check(start.empty(), "a plugin entry waits for its outcome rather than printing a loading stub");
    const std::vector<std::wstring> meta = presenter.Feed(
        L"[2026-12-24T14:33:47.311Z] INFO  plugin 'CK2NET': handle 1, version 0.1.0.0 by CK2SE contributors");
    Check(meta.empty(), "plugin metadata is folded into the same entry");
    const std::vector<std::wstring> outcome = presenter.Feed(
        L"[2026-12-24T14:33:47.314Z] ERROR plugin 'CK2NET': rejected - Load returned false");
    const std::wstring outcomeText = Join(outcome);
    Check(Contains(outcomeText, L"[rejected] CK2NET 0.1.0.0 by CK2SE contributors") &&
              Contains(outcomeText, L"reason: Load returned false"),
          "the plugin entry prints as soon as its outcome line arrives");

    const std::vector<std::wstring> skip1 = presenter.Feed(
        L"[2026-12-24T14:33:47.321Z] WARN  plugins: mod 'A': descriptor has no path - skipped");
    const std::vector<std::wstring> skip2 = presenter.Feed(
        L"[2026-12-24T14:33:47.322Z] WARN  plugins: mod 'B': descriptor has no path - skipped");
    Check(skip1.empty() && skip2.empty(), "consecutive mod-skip warnings are buffered for grouping");
    const std::vector<std::wstring> next = presenter.Feed(
        L"[2026-12-24T14:33:47.350Z] INFO  plugins: 2 loaded, 4 rejected");
    const std::wstring nextText = Join(next);
    Check(Contains(nextText, L"2 mod(s) skipped: descriptor has no path - skipped"),
          "the mod-skip summary prints as soon as a different line arrives");
    Check(Contains(nextText, L"  summary  2 loaded, 4 rejected"),
          "the following summary line prints in the same live step");

    const std::vector<std::wstring> single = presenter.Feed(
        L"[2026-12-24T14:33:47.351Z] WARN  plugins: mod 'Solo': directory C:\\x does not exist - skipped");
    const std::vector<std::wstring> flush = presenter.Finish();
    const std::wstring flushText = Join(flush) + Join(single);
    Check(Contains(flushText, L"plugins: mod 'Solo': directory C:\\x does not exist - skipped"),
          "a single mod-skip warning keeps its full detail");
    Check(!Contains(flushText, L"mod(s) skipped"),
          "a single mod-skip warning is not turned into a count summary");
}

void TestPluginNameTransition() {
    LogPresenter presenter(Theme(false), false);
    const std::wstring text = Join(FeedAll(presenter, {
        L"[2026-12-24T14:33:47.314Z] INFO  plugin 'wasd_pan': loading C:\\CK2SE\\plugins\\wasd_pan.dll",
        L"[2026-12-24T14:33:47.315Z] INFO  plugin 'WasdPan': config: wasd_pan.json is absent - every lookup misses",
        L"[2026-12-24T14:33:47.315Z] INFO  plugin 'WasdPan': handle 2, version 3.0.0.0 by CK2SE contributors",
        L"[2026-12-24T14:33:47.316Z] INFO  plugin 'WasdPan': load: WASD map panning v3.0",
        L"[2026-12-24T14:33:47.316Z] ERROR plugin 'WasdPan': hook id 24172 refused: RefusedNoResolver",
        L"[2026-12-24T14:33:47.317Z] ERROR plugin 'WasdPan': rejected - Load returned false",
    }));
    Check(Contains(text, L"[rejected] WasdPan 3.0.0.0 by CK2SE contributors"),
          "the declared plugin name replaces the loading file id");
    Check(text.find(L"[rejected]") == text.rfind(L"[rejected]"),
          "a mismatched id/declared name produces one plugin entry");
    Check(text.find(L"[loading]") == std::wstring::npos,
          "a mismatched id/declared name leaves no loading stub");
    Check(Contains(text, L"      config: wasd_pan.json is absent - every lookup misses"),
          "details print indented with the plugin prefix stripped");
    Check(text.find(L"plugin 'WasdPan':") == std::wstring::npos,
          "details do not repeat the plugin prefix");
}

void TestInterleavedPluginLoad() {
    LogPresenter presenter(Theme(false), false);
    presenter.Feed(
        L"[2026-12-24T14:33:47.349Z] INFO  plugin 'SamplePlugin' (mod 'CK2SE Test Mod'): loading C:\\m\\sample.dll");
    presenter.Feed(
        L"[2026-12-24T14:33:47.349Z] INFO  plugin 'SamplePlugin' (mod 'CK2SE Test Mod'): handle 6, version 1.0.0.0 by gui");
    const std::vector<std::wstring> between = presenter.Feed(
        L"[2026-12-24T14:33:47.350Z] INFO  messaging: plugin 'SamplePlugin' listens for 'CK2SE'");
    Check(!Contains(Join(between), L"[loading]"),
          "an interleaved non-plugin line does not split a pending plugin entry");
    const std::wstring outcome = Join(presenter.Feed(
        L"[2026-12-24T14:33:47.350Z] INFO  plugin 'SamplePlugin' (mod 'CK2SE Test Mod'): Load returned true"));
    Check(Contains(outcome, L"[loaded]   SamplePlugin (mod 'CK2SE Test Mod') 1.0.0.0 by gui"),
          "the plugin entry prints once with its outcome after an interleaved line");
    Check(outcome.find(L"[loading]") == std::wstring::npos,
          "the interleaved line produces no duplicate loading entry");
}

void TestPendingFlush() {
    LogPresenter presenter(Theme(false), false);
    presenter.Feed(
        L"[2026-12-24T14:33:47.310Z] INFO  plugin 'CK2NET': loading C:\\CK2SE\\plugins\\ck2net.dll");
    presenter.Feed(
        L"[2026-12-24T14:33:47.311Z] INFO  plugin 'CK2NET': handle 1, version 0.1.0.0 by CK2SE contributors");
    const std::wstring tail = Join(presenter.Finish());
    Check(Contains(tail, L"[loading]  CK2NET 0.1.0.0 by CK2SE contributors"),
          "an entry with no outcome is still shown when the log ends");
}

void TestTimestampOffDefault() {
    Theme theme;
    Check(!theme.color(), "a default theme does not color output");
}

}  // namespace

int main() {
    TestPlainSample();
    TestTimestamps();
    TestColor();
    TestLiveAndGrouping();
    TestPendingFlush();
    TestPluginNameTransition();
    TestInterleavedPluginLoad();
    TestTimestampOffDefault();

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
