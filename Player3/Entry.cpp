#include "pch.h"
#include "CApplication.h"
#include "CWindowMain.h"

#include "eck\AutoLink.h"

#include "CPlayList.h"

#if defined _WIN64
#pragma comment(lib, R"(Bass\bass_x64.lib)")
#pragma comment(lib, R"(Bass\bass_fx_x64.lib)")
#pragma comment(lib, R"(Bass\bassmidi_x64.lib)")
#elif defined _WIN32
#pragma comment(lib, R"(Bass\bass.lib)")
#pragma comment(lib, R"(Bass\bass_fx.lib)")
#pragma comment(lib, R"(Bass\bassmidi.lib)")
#endif
#pragma comment(lib, "RuntimeObject.lib")

int APIENTRY wWinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ PWSTR pszCmdLine,
    _In_ int nCmdShow)
{
    _CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_LEAK_CHECK_DF);
    HRESULT hr;
    hr = CoInitialize(nullptr);
    EckCheckHResult(hr, L"CoInitialize failed", hr);
    hr = RoInitialize(RO_INIT_SINGLETHREADED);
    EckCheckHResult(hr, L"RoInitialize failed", hr);

    UINT uErr;
    const auto r = eck::Initialize(hInstance, nullptr, &uErr);
    EckCheckBool(r == eck::Result::Ok, L"eck::Initialize failed", (UINT)r, uErr);

    const auto ptc = eck::TcCurrent();
    hr = ptc->InitializeDispatcherQueue();
    EckCheckHResult(hr, L"ThreadContext::InitializeDispatcherQueue failed", hr);
    hr = ptc->CreateDCompositionCompositor();
    EckCheckHResult(hr, L"ThreadContext::CreateDCompositionCompositor failed", hr);

    App = new CApplication{};
    //#ifdef _DEBUG
    App->ListManager().LoadList(L"D:\\test - 副本"sv);
    auto pList = App->ListManager().AtList(4);
    pList->LtmEnsureLoaded();
    App->Player().SetList(pList);
    //#endif

    const auto pWnd = new CWindowMain{};
    const auto hMon = eck::GetOwnerMonitor(nullptr);
    const auto iDpi = eck::GetMonitorDpi(hMon);
    SIZE Size{ 940, 620 };
    eck::DpiScale(Size, iDpi);
    const auto pt = eck::CalculateCenterWindowPosition(nullptr, Size.cx, Size.cy, false);

    pWnd->SetUserDpi(iDpi);
    pWnd->RdSetPresentMode(Dui::PresentMode::UiCompositionSurface);
    pWnd->Create(L"Player3", WS_OVERLAPPEDWINDOW, 0,
        pt.x, pt.y, Size.cx, Size.cy, nullptr, 0);
    pWnd->Show(SW_SHOW);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0))
    {
        if (!eck::PreTranslateMessage(msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    delete pWnd;
    delete App;
    eck::TcUninitialize();
    eck::Uninitialize();
    CoUninitialize();
    return (int)msg.wParam;
}