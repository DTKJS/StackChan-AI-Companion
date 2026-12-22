// Read only visible, enabled Codex approval controls. Never invoke controls or read chat text.
#include <windows.h>
#include <initguid.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <cwctype>
#include <string>
using Microsoft::WRL::ComPtr;

namespace {
using Text = std::wstring;
struct Choices {
    bool allow = false, deny = false, yes = false, no = false, remember = false, needs_input = false;
    void add(Text s) {
        for (auto &c : s) c = std::towlower(c);
        auto offset = s.find_first_not_of(L" \r\n\t0123456789.)、. ");
        if (offset == Text::npos) return;
        s.erase(0, offset);
        auto starts = [&](const wchar_t *prefix) { return s.rfind(prefix, 0) == 0; };
        allow |= starts(L"批准") || starts(L"允许") || starts(L"始终允许") || starts(L"继续运行") ||
                 starts(L"approve") || s == L"allow" || starts(L"allow ") || starts(L"always allow") ||
                 starts(L"accept") || s == L"run" || starts(L"run ");
        deny |= starts(L"拒绝") || starts(L"不允许") || starts(L"拒绝运行") ||
                starts(L"deny") || starts(L"reject") || starts(L"decline");
        yes |= s == L"是" || starts(L"是，") || starts(L"yes,") || s == L"yes";
        no |= s == L"否" || starts(L"否，") || starts(L"不，") || s == L"no" || starts(L"no,");
        remember |= s.find(L"不再询问") != Text::npos || s.find(L"不再提示") != Text::npos ||
                    s.find(L"don't ask again") != Text::npos || s.find(L"don’t ask again") != Text::npos;
        needs_input |= s == L"需要输入" || s == L"等待输入" || s == L"needs input" ||
                       s == L"input needed" || s == L"waiting for input" || s == L"waiting for approval";
    }
    bool approval(bool accept_needs_input = false) const {
        return (allow && deny) || (yes && no && remember) || (accept_needs_input && needs_input);
    }
};
#ifndef TEST_CHOICES
enum class Target { Codex, Antigravity };
struct Probe { IUIAutomation *ui; Target target; bool found = false; };
BOOL CALLBACK inspect(HWND hwnd, LPARAM arg) {
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return TRUE;
    wchar_t cls[64];
    if (!GetClassNameW(hwnd, cls, 64) || wcsncmp(cls, L"Chrome_WidgetWin_", 17)) return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return TRUE;
    wchar_t path[2048]; DWORD size = 2048;
    BOOL ok = QueryFullProcessImageNameW(proc, 0, path, &size); CloseHandle(proc);
    if (!ok) return TRUE;
    Text exe(path, size);
    for (auto &c : exe) c = std::towlower(c);
    auto &probe = *reinterpret_cast<Probe*>(arg);
    if (probe.target == Target::Codex) {
        if (exe.find(L"\\windowsapps\\openai.codex_") == Text::npos ||
            !(exe.ends_with(L"\\app\\chatgpt.exe") || exe.ends_with(L"\\app\\codex.exe"))) return TRUE;
    } else {
        if (!exe.ends_with(L"\\antigravity.exe")) return TRUE;
    }
    auto ui = probe.ui;
    ComPtr<IUIAutomationElement> root;
    if (FAILED(ui->ElementFromHandle(hwnd, &root)) || !root) return TRUE;
    ComPtr<IUIAutomationCondition> buttons, radios, options, types, enabled, visible, usable, query;
    VARIANT v{}; v.vt = VT_I4; v.lVal = UIA_ButtonControlTypeId;
    if (FAILED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &buttons))) return TRUE;
    v.lVal = UIA_RadioButtonControlTypeId;
    if (FAILED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &radios))) return TRUE;
    v.lVal = UIA_ListItemControlTypeId;
    if (FAILED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &options))) return TRUE;
    IUIAutomationCondition *kinds[] = {buttons.Get(), radios.Get(), options.Get()};
    if (FAILED(ui->CreateOrConditionFromNativeArray(kinds, 3, &types))) return TRUE;
    v.vt = VT_BOOL; v.boolVal = VARIANT_TRUE;
    if (FAILED(ui->CreatePropertyCondition(UIA_IsEnabledPropertyId, v, &enabled))) return TRUE;
    v.boolVal = VARIANT_FALSE;
    if (FAILED(ui->CreatePropertyCondition(UIA_IsOffscreenPropertyId, v, &visible)) ||
        FAILED(ui->CreateAndCondition(enabled.Get(), visible.Get(), &usable)) ||
        FAILED(ui->CreateAndCondition(types.Get(), usable.Get(), &query))) return TRUE;
    ComPtr<IUIAutomationCacheRequest> cache;
    ComPtr<IUIAutomationElementArray> controls;
    if (FAILED(ui->CreateCacheRequest(&cache)) || FAILED(cache->AddProperty(UIA_NamePropertyId)) ||
        FAILED(root->FindAllBuildCache(TreeScope_Descendants, query.Get(), cache.Get(), &controls)) || !controls) return TRUE;
    int count = 0; controls->get_Length(&count);
    Choices choices;
    for (int i=0; i<count; ++i) {
        ComPtr<IUIAutomationElement> el; BSTR name = nullptr;
        if (SUCCEEDED(controls->GetElement(i, &el)) && el && SUCCEEDED(el->get_CachedName(&name)) && name) {
            if (SysStringLen(name) <= 512) choices.add(name);
            SysFreeString(name);
            if (choices.approval(probe.target == Target::Antigravity)) { probe.found = true; return FALSE; }
        }
    }
    return TRUE;
}
#endif
}
#ifndef TEST_CHOICES
namespace {
int probe_target(Target target) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 0;
    bool found = false;
    {
        ComPtr<IUIAutomation> ui;
        if (SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_IUIAutomation, (void**)ui.GetAddressOf()))) {
            Probe p{ui.Get(), target}; EnumWindows(inspect, reinterpret_cast<LPARAM>(&p)); found = p.found;
        }
    }
    CoUninitialize(); return found;
}
}
extern "C" __declspec(dllexport) int approval_visible() {
    return probe_target(Target::Codex);
}
extern "C" __declspec(dllexport) int agy_approval_visible() {
    return probe_target(Target::Antigravity);
}
#else
#include <cassert>
int main() {
    Choices a; a.add(L"自动审批"); a.add(L"批准"); assert(!a.approval()); a.add(L"拒绝"); assert(a.approval());
    Choices b; b.add(L"1. Yes"); b.add(L"3. No"); assert(!b.approval()); b.add(L"2. Yes, and don't ask again"); assert(b.approval());
    Choices c; c.add(L"正在运行"); c.add(L"等待批准"); assert(!c.approval());
    Choices d; d.add(L"运行中"); assert(!d.approval(true)); d.add(L"需要输入"); assert(!d.approval(false)); assert(d.approval(true));
}
#endif
