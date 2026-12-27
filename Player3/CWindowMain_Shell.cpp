#include "pch.h"
#include "CWindowMain.h"
#include "CApplication.h"

enum
{
    IDTBB_PREV,
    IDTBB_PLAY,
    IDTBB_NEXT,
};

HRESULT CWindowMain::TblScaleButtonImage(
    AppImage eImage,
    ComPtr<IWICBitmapSource>& pSource) noexcept
{
    HRESULT hr;

    ComPtr<IWICBitmapSource> pBitmap;
    hr = m_ImageMgr.AtlasCropWicBitmap(eImage, pBitmap);
    if (FAILED(hr))
        return hr;

    const auto cxy = eck::DpiScale(20, GetWindowDpi());
    ComPtr<IWICBitmapScaler> pScaler;
    hr = eck::WicScaleBitmap(
        pScaler.Self(),
        pBitmap.Get(),
        cxy, cxy,
        WICBitmapInterpolationModeFant);
    if (FAILED(hr))
        return hr;

    pSource = std::move(pScaler);
    return S_OK;
}

HRESULT CWindowMain::TblCreateGhostWindow(PCWSTR pszText) noexcept
{
    m_WndTbGhost.Initialize(this);
    m_WndTbGhost.Create(
        pszText,
        WS_OVERLAPPEDWINDOW,
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP,
        -32000, -32000, 0, 0, nullptr, nullptr);
    return S_OK;
}

HRESULT CWindowMain::TblSetup() noexcept
{
    m_pTaskbarList->UnregisterTab(m_WndTbGhost.Handle);
    m_pTaskbarList->RegisterTab(m_WndTbGhost.Handle, Handle);
#pragma warning(suppress: 6387)// 可能为NULL
    m_pTaskbarList->SetTabOrder(m_WndTbGhost.Handle, nullptr);

    HICON hiPrev, hiNext;
    ComPtr<IWICBitmapSource> pBitmap;

    TblScaleButtonImage(AppImage::PreviousSolid, pBitmap);
    eck::WicCreateIcon(hiPrev, pBitmap.Get());

    TblScaleButtonImage(AppImage::TriangleSolid, pBitmap);
    DestroyIcon(m_hiTbPlay);
    eck::WicCreateIcon(m_hiTbPlay, pBitmap.Get());

    TblScaleButtonImage(AppImage::PauseSolid, pBitmap);
    DestroyIcon(m_hiTbPause);
    eck::WicCreateIcon(m_hiTbPause, pBitmap.Get());

    TblScaleButtonImage(AppImage::NextSolid, pBitmap);
    eck::WicCreateIcon(hiNext, pBitmap.Get());

    THUMBBUTTON tb[3]{};
    constexpr auto dwMask = THB_ICON | THB_TOOLTIP;
    tb[0].dwMask = dwMask;
    tb[0].hIcon = hiPrev;
    tb[0].iId = IDTBB_PREV;
    EckCopyConstStringW(tb[0].szTip, L"上一曲");

    tb[1].dwMask = dwMask;
    tb[1].hIcon = m_hiTbPlay;
    tb[1].iId = IDTBB_PLAY;
    EckCopyConstStringW(tb[1].szTip, L"播放");

    tb[2].dwMask = dwMask;
    tb[2].hIcon = hiNext;
    tb[2].iId = IDTBB_NEXT;
    EckCopyConstStringW(tb[2].szTip, L"下一曲");

    const auto hr = m_pTaskbarList->ThumbBarAddButtons(
        m_WndTbGhost.Handle, ARRAYSIZE(tb), tb);
    DestroyIcon(hiNext);
    DestroyIcon(hiPrev);
    return hr;
}

HRESULT CWindowMain::TblUpdateToolBarIcon() noexcept
{
    HICON hiPrev, hiNext;
    ComPtr<IWICBitmapSource> pBitmap;
    TblScaleButtonImage(AppImage::PreviousSolid, pBitmap);
    eck::WicCreateIcon(hiPrev, pBitmap.Get());

    TblScaleButtonImage(AppImage::TriangleSolid, pBitmap);
    DestroyIcon(m_hiTbPlay);
    eck::WicCreateIcon(m_hiTbPlay, pBitmap.Get());

    TblScaleButtonImage(AppImage::PauseSolid, pBitmap);
    DestroyIcon(m_hiTbPause);
    eck::WicCreateIcon(m_hiTbPause, pBitmap.Get());

    TblScaleButtonImage(AppImage::NextSolid, pBitmap);
    eck::WicCreateIcon(hiNext, pBitmap.Get());

    THUMBBUTTON tb[3]{};
    constexpr auto dwMask = THB_ICON;
    tb[0].dwMask = dwMask;
    tb[0].hIcon = hiPrev;
    tb[0].iId = IDTBB_PREV;

    tb[1].dwMask = dwMask;
    tb[1].hIcon = m_hiTbPlay;
    tb[1].iId = IDTBB_PLAY;

    tb[2].dwMask = dwMask;
    tb[2].hIcon = hiNext;
    tb[2].iId = IDTBB_NEXT;

    m_pTaskbarList->ThumbBarUpdateButtons(m_WndTbGhost.Handle, ARRAYSIZE(tb), tb);
    DestroyIcon(hiNext);
    DestroyIcon(hiPrev);
    return S_OK;
}

HRESULT CWindowMain::TblInitialize() noexcept
{
    if (m_pTaskbarList.Get())
        return S_FALSE;
    HRESULT hr;

    hr = m_pTaskbarList.CreateInstance(CLSID_TaskbarList);
    if (FAILED(hr))
        return hr;
    hr = m_pTaskbarList->HrInit();
    if (FAILED(hr))
        return hr;
    m_WndTbGhost.SetTaskbarList(m_pTaskbarList.Get());
    return S_OK;
}

bool CWindowMain::TblOnCommand(WPARAM wParam) noexcept
{
    if (HIWORD(wParam) != THBN_CLICKED)
        return false;
    switch (LOWORD(wParam))
    {
    case IDTBB_NEXT:
        App->Player().Next();
        return true;
    case IDTBB_PLAY:
        App->Player().PlayOrPause();
        return true;
    case IDTBB_PREV:
        App->Player().Previous();
        return true;
    }
    return false;
}

HRESULT CWindowMain::TblUpdateState() noexcept
{
    HRESULT hr;
    const auto& Player = App->Player();
    if (Player.IsActive())
        hr = m_pTaskbarList->SetProgressState(
            Handle, Player.IsPaused() ? TBPF_PAUSED : TBPF_NORMAL);
    else
        hr = m_pTaskbarList->SetProgressState(Handle, TBPF_NOPROGRESS);
    if (FAILED(hr)) return hr;

    const auto bPauseIcon = (Player.IsActive() && !Player.IsPaused());
    THUMBBUTTON tb{};
    tb.dwMask = THB_ICON | THB_TOOLTIP;
    tb.iId = IDTBB_PLAY;
    tb.hIcon = bPauseIcon ? m_hiTbPause : m_hiTbPlay;
    if (bPauseIcon)
        EckCopyConstStringW(tb.szTip, L"暂停");
    else
        EckCopyConstStringW(tb.szTip, L"播放");
    return m_pTaskbarList->ThumbBarUpdateButtons(m_WndTbGhost.Handle, 1, &tb);
}

HRESULT CWindowMain::TblUpdateProgress() noexcept
{
    const auto& Player = App->Player();
    return m_pTaskbarList->SetProgressValue(Handle,
        ULONGLONG(Player.GetCurrentTime() * 1000.),
        ULONGLONG(Player.GetTotalTime() * 1000.));
}

HRESULT CWindowMain::TblOnTaskbarButtonCreated() noexcept
{
    HRESULT hr;
    if (FAILED(hr = TblSetup()))
        return hr;
    m_WndTbGhost.SetIconicThumbnail();
    if (FAILED(hr = TblUpdateToolBarIcon()))
        return hr;
    if (FAILED(hr = TblUpdateState()))
        return hr;
    if (FAILED(hr = TblUpdateProgress()))
        return hr;
    return S_OK;
}

void CWindowMain::SmtcpButtonPressed(
    wm::SystemMediaTransportControlsButton eButton) noexcept
{
    switch (eButton)
    {
    case wm::SystemMediaTransportControlsButton_Play:
        App->Player().PlayOrPause(false);
        break;
    case wm::SystemMediaTransportControlsButton_Pause:
        App->Player().PlayOrPause(true);
        break;
    case wm::SystemMediaTransportControlsButton_Next:
        App->Player().Next();
        break;
    case wm::SystemMediaTransportControlsButton_Previous:
        App->Player().Previous();
        break;
    default:
        return;
    }
    SmtcUpdateState();
    SmtcUpdateTimeLinePosition();
}

HRESULT CWindowMain::SmtcInitialize() noexcept
{
    HRESULT hr;
    m_pSmtc.Clear();

    PWSTR pszProgramPath;
    hr = SHGetKnownFolderPath(FOLDERID_CommonPrograms, 0, nullptr, &pszProgramPath);
    if (SUCCEEDED(hr))
    {
        eck::CStringW rsLink{ pszProgramPath };
        rsLink.PushBack(EckArgString(L"\\" ECK_APP_NAME L".lnk"));
        if (!PathFileExistsW(rsLink.Data()))
        {
            eck::CreateShortcut(
                rsLink.Data(),
                NtCurrentPeb()->ProcessParameters->ImagePathName.Buffer);
        }
        CoTaskMemFree(pszProgramPath);
    }

    eck::CFastHString ClassName{};
    ClassName.Assign(RuntimeClass_Windows_Storage_Streams_RandomAccessStreamReference);
    hr = RoGetActivationFactory(ClassName.Get(), IID_PPV_ARGS(&m_pStreamFactory));
    if (FAILED(hr))
        return hr;

    ClassName.Assign(RuntimeClass_Windows_Media_SystemMediaTransportControlsTimelineProperties);
    ComPtr<IInspectable> pTimeLine;
    hr = RoActivateInstance(ClassName.Get(), &pTimeLine);
    if (FAILED(hr))
        return hr;
    hr = pTimeLine.As(m_pSmtcTimeLine);
    if (FAILED(hr))
        return hr;

    ClassName.Assign(RuntimeClass_Windows_Media_SystemMediaTransportControls);
    ComPtr<ISystemMediaTransportControlsInterop> pFactory;
    hr = RoGetActivationFactory(ClassName.Get(), IID_PPV_ARGS(&pFactory));
    if (FAILED(hr))
        return hr;
    hr = pFactory->GetForWindow(Handle, IID_PPV_ARGS(&m_pSmtc));
    if (FAILED(hr))
        return hr;

    m_pSmtc->put_IsEnabled(true);
    m_pSmtc->put_IsPlayEnabled(true);
    m_pSmtc->put_IsPauseEnabled(true);
    m_pSmtc->put_IsNextEnabled(true);
    m_pSmtc->put_IsPreviousEnabled(true);

    const auto ptc = eck::TcCurrent();
    const auto pHandler = eck::MakeComTypedEventHandler<
        wm::SystemMediaTransportControls*,
        wm::SystemMediaTransportControlsButtonPressedEventArgs*>(
            [this, ptc](
                wm::ISystemMediaTransportControls* pSender,
                wm::ISystemMediaTransportControlsButtonPressedEventArgs* pArgs) noexcept
            {
                wm::SystemMediaTransportControlsButton eButton;
                pArgs->get_Button(&eButton);
                if (eck::TcCurrent() == ptc)
                    SmtcpButtonPressed(eButton);
                else
                    ptc->QueueCallback([this, eButton]() noexcept
                        {
                            SmtcpButtonPressed(eButton);
                        });
            });

    m_pSmtc->add_ButtonPressed(pHandler.Get(), &m_SmtcButtonPressedToken);
    return S_OK;
}

HRESULT CWindowMain::SmtcUpdateDisplay() noexcept
{
    HRESULT hr;
    ComPtr<wm::ISystemMediaTransportControlsDisplayUpdater> pUpdater;
    hr = m_pSmtc->get_DisplayUpdater(&pUpdater);
    if (FAILED(hr))
        return hr;

    pUpdater->ClearAll();
    pUpdater->put_Type(wm::MediaPlaybackType_Music);

    ComPtr<wm::IMusicDisplayProperties> pProp;
    hr = pUpdater->get_MusicProperties(&pProp);
    if (FAILED(hr))
    {
        pUpdater->Update();
        return hr;
    }

    const auto& mi = App->Player().GetMusicSimpleData();
    eck::CFastHString hs{};

    hs.Assign(mi.rsTitle.ToStringView());
    pProp->put_Title(hs.Get());

    hs.Assign(mi.slArtist.FrontData());
    pProp->put_Artist(hs.Get());

    ComPtr<wm::IMusicDisplayProperties2> pProp2;
    pProp.As(pProp2);
    if (pProp2)
    {
        hs.Assign(mi.rsAlbum.ToStringView());
        pProp2->put_AlbumTitle(hs.Get());
        pProp2->put_TrackNumber(mi.nTrack);
        if (!mi.rsGenre.IsEmpty())
        {
            ComPtr<wf::Collections::IVector<HSTRING>> pGenres;
            pProp2->get_Genres(&pGenres);
            if (pGenres)
            {
                hs.Assign(mi.rsGenre.ToStringView());
                pGenres->Append(hs.Get());
            }
        }
    }
    ComPtr<wm::IMusicDisplayProperties3> pProp3;
    pProp.As(pProp3);
    if (pProp3)
        pProp3->put_AlbumTrackCount(mi.cTotalTrack);

    if (const auto pPicture = mi.GetMainCover())
    {
        ComPtr<IStream> pPictureStream;
        hr = pPicture->CreateStream(pPictureStream.Self(), true);
        if (FAILED(hr))
            return hr;

        ComPtr<ws::Streams::IRandomAccessStream> pRandomStream;
        hr = CreateRandomAccessStreamOverStream(
            pPictureStream.Get(),
            BSOS_DEFAULT,
            IID_PPV_ARGS(&pRandomStream));
        if (FAILED(hr))
            return hr;

        ComPtr<ws::Streams::IRandomAccessStreamReference> pStreamRef;
        hr = m_pStreamFactory->CreateFromStream(pRandomStream.Get(), &pStreamRef);
        if (FAILED(hr))
            return hr;

        hr = pUpdater->put_Thumbnail(pStreamRef.Get());
        if (FAILED(hr))
            return hr;

        hr = pUpdater->Update();
        if (FAILED(hr))
            return hr;
    }
    return S_OK;
}

HRESULT CWindowMain::SmtcOnCommonTick() noexcept
{
    const auto ullTick = NtGetTickCount64();
    if (ullTick - m_mtsSmtcLastUpdate >= 1000)
    {
        m_mtsSmtcLastUpdate = ullTick;
        return SmtcUpdateTimeLinePosition();
    }
    return S_FALSE;
}

HRESULT CWindowMain::SmtcUpdateTimeLineRange() noexcept
{
    HRESULT hr;
    if (!m_pSmtcTimeLine)
        return S_FALSE;
    ComPtr<wm::ISystemMediaTransportControls2> pSmtc2;
    hr = m_pSmtc.As(pSmtc2);
    if (FAILED(hr))
        return hr;

    m_pSmtcTimeLine->put_Position({});
    m_pSmtcTimeLine->put_StartTime({});
    m_pSmtcTimeLine->put_MinSeekTime({});

    const auto s = App->Player().GetTotalTime();
    const wf::TimeSpan ts{ LONGLONG(s * 1000 * 10000) };
    m_pSmtcTimeLine->put_EndTime(ts);
    m_pSmtcTimeLine->put_MaxSeekTime(ts);

    hr = pSmtc2->UpdateTimelineProperties(m_pSmtcTimeLine.Get());
    if (FAILED(hr))
        return hr;
    hr = m_pSmtc->put_PlaybackStatus(wm::MediaPlaybackStatus_Playing);
    if (FAILED(hr))
        return hr;
    return S_OK;
}

HRESULT CWindowMain::SmtcUpdateTimeLinePosition() noexcept
{
    HRESULT hr;
    if (!m_pSmtcTimeLine)
        return S_FALSE;
    ComPtr<wm::ISystemMediaTransportControls2> pSmtc2;
    hr = m_pSmtc.As(pSmtc2);
    if (FAILED(hr))
        return hr;

    const auto s = App->Player().GetCurrentTime();
    const wf::TimeSpan ts{ LONGLONG(s * 1000 * 10000) };
    hr = m_pSmtcTimeLine->put_Position(ts);
    if (FAILED(hr))
        return hr;
    hr = pSmtc2->UpdateTimelineProperties(m_pSmtcTimeLine.Get());
    if (FAILED(hr))
        return hr;
    return S_OK;
}

HRESULT CWindowMain::SmtcUpdateState() noexcept
{
    const auto& Player = App->Player();
    wm::MediaPlaybackStatus eStatus;
    if (!Player.IsActive())
        eStatus = wm::MediaPlaybackStatus_Closed;
    else if (Player.IsPaused())
        eStatus = wm::MediaPlaybackStatus_Paused;
    else
        eStatus = wm::MediaPlaybackStatus_Playing;
    return m_pSmtc->put_PlaybackStatus(eStatus);
}

void CWindowMain::SmtcUninitialize() noexcept
{
    m_pSmtc->remove_ButtonPressed(m_SmtcButtonPressedToken);
}