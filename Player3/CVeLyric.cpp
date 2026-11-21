#include "pch.h"
#include "CVeLyric.h"
#include "CLyricRendererD2D.h"

enum
{
    IDT_MOUSEIDLE = 1001,
    TE_MOUSEIDLE = 500,
    T_MOUSEIDLEMAX = 4500,
};

constexpr inline float DurationSelectionBack{ 300.f };  // 歌词选中背景动画时长
constexpr inline float DurationScrollExpand{ 200.f };   // 滚动展开动画时长
constexpr inline float DurationDelay{ 500.f };          // 每个项目的延迟动画时长

constexpr inline float DurationItemDelay{ 350.f };      // 基准延迟间隔，所有动画在此时间内启动完毕
constexpr inline float DurationItemDelayMaximum{ 70.f };
constexpr inline float DurationItemDelayMinimum{ 12.f };

void CVeLyric::ScrAnimationCallback(const Dui::IScrollController::SCC_CALLBACK_DATA& Data) noexcept
{
    if (IsEmpty())
        return;

    const auto& sv = m_SB.GetScrollView();
    if (m_bEnlarging)
    {
        m_fAnValue = eck::Easing::OutCubic(
            sv.GetCurrentTime(),
            1.f,
            m_kMaxScale - 1.f,
            sv.GetDuration());
        if (sv.GetCurrentTime() >= sv.GetDuration())
        {
            m_bEnlarging = false;
            m_idxPrevAnItem = -1;
            m_fAnValue = m_kMaxScale;
        }
    }

    EckAssert(DurationScrollExpand < (float)sv.GetDuration());
    if (m_bScrollExpand)
    {
        const auto ms = sv.TlGetCurrentInterval();
        if (m_bSeEnlarging)
            m_msScrollExpand += ms;
        else
            m_msScrollExpand -= ms;

        m_kScrollExpand = eck::Easing::Linear(
            m_msScrollExpand,
            1.f,
            m_kMaxScale - 1.f,
            DurationScrollExpand);

        if (m_msScrollExpand >= DurationScrollExpand ||
            m_msScrollExpand <= 0.f)
        {
            m_bScrollExpand = false;
            m_kScrollExpand = m_bSeEnlarging ? m_kMaxScale : 1.f;
            m_msScrollExpand = m_bSeEnlarging ? DurationScrollExpand : 0.f;
        }
    }

    ScrDoItemScroll(Data.fPos);

    ItmReCalculateTop();
    Invalidate();
}

RcPtr<Dui::CTheme> CVeLyric::TmMakeDefaultTheme(bool bDark) noexcept
{
    auto p = Dui::CListView::TmMakeDefaultTheme(bDark);
    p->SetColorCollection(TmMakeDefaultColorCollection(bDark).Get());
    return p;
}

RcPtr<Dui::CColorCollection> CVeLyric::TmMakeDefaultColorCollection(bool bDark) noexcept
{
    auto p = bDark ?
        Dui::TmsMakeColorCollectionDark() :
        Dui::TmsMakeColorCollectionLight();
    if (bDark)
    {
        p->Set(IdCrText, CrdText);
        p->Set(IdCrTextActive, CrdTextActive);
    }
    else
    {
        p->Set(IdCrText, CrlText);
        p->Set(IdCrTextActive, CrlTextActive);
    }
    return p;
}

const RcPtr<Dui::CTheme>& CVeLyric::TmDefaultTheme(bool bDark) noexcept
{
    static auto p1{ TmMakeDefaultTheme(true) };
    static auto p2{ TmMakeDefaultTheme(false) };
    return bDark ? p1 : p2;
}

const RcPtr<Dui::CColorCollection>& CVeLyric::TmDefaultColorCollection(bool bDark) noexcept
{
    static auto p1{ TmMakeDefaultColorCollection(true) };
    static auto p2{ TmMakeDefaultColorCollection(false) };
    return bDark ? p1 : p2;
}

void CVeLyric::ItmReCalculateTop() noexcept
{
    if (IsEmpty())
    {
        m_idxTop = 0;
        return;
    }
    m_idxTop = ItmIndexFromY(0.f);
    if (m_idxTop < 0)
        m_idxTop = (int)m_vItem.size() - 1;
}

void CVeLyric::MiBeginDetect() noexcept
{
    if (!m_tMouseIdle)
        SetTimer(IDT_MOUSEIDLE, TE_MOUSEIDLE);
    m_tMouseIdle = T_MOUSEIDLEMAX;
}

int CVeLyric::ItmHitTest(Kw::Vector2 pt) noexcept
{
    for (int i = m_idxTop; i < (int)m_vItem.size(); ++i)
    {
        const auto rc = ItmGetRect(i);
        if (eck::PointInRect(rc, pt))
            return i;
        if (rc.top > GetHeight())
            break;
    }
    return -1;
}

float CVeLyric::ItmPaint(int idx) noexcept
{
    const auto& e = m_vItem[idx];
    LRD_DRAW Opt
    {
        .idx = idx,
        .eAlign = m_eAlignH,
        .x = e.x,
        .y = e.y,
        .cx = e.cx,
        .cy = e.cy,
        .cxMain = e.cxMain,
        .cxTranslation = e.cxTranslation,
        .fScale = m_fAnValue,
        .kAnSelBkg = e.ecBack.K,
        .kScrollExpand = m_kScrollExpand,
        .kMaxScale = m_kMaxScale,
        .cxyItemMargin = m_cxyItemMargin,
        .pTlMain = e.pTlMain.Get(),
        .pTlTranslation = e.pTlTranslation.Get(),
    };
    if (e.bAnBack)
        Opt.uFlags |= LRIF_AN_BACK;
    if (m_bScrollExpand || MiIsManualScroll())
        Opt.uFlags |= LRIF_SCROLL_EXPAND;

    if (idx == m_idxPrevAnItem)
        Opt.uFlags |= LRIF_PREV_AN;
    else if (idx == m_idxCurrAnItem)
        Opt.uFlags |= LRIF_CURR_AN;

    if (e.bSelected)
        Opt.ss = SsSelected;
    else
        if (idx == m_idxHot || e.bAnBack)
            Opt.ss = SsHot;
        else
            Opt.ss = SsNormal;

    m_pRenderer->LrDrawItem(Opt);

#ifdef _DEBUG
    {
        WCHAR szDbg[eck::TcvIntBufferSize<int>()];
        const auto [_, pEnd] = eck::TcvFromInt(EckArgString(szDbg), idx);

        auto rc{ ItmGetRect(idx) };
        rc.right = rc.left + GetWidth();
        ElementToClient(rc);

        GetDC()->DrawTextW(
            szDbg, int(pEnd - szDbg),
            GetTextFormat().Get(),
            rc,
            GetWindow().CcSetBrushColor(D2D1::ColorF{
                (ItmIsDelaying() && ItmInDelayRange(idx)) ?
                D2D1::ColorF::Green : D2D1::ColorF::Red }));
    }
#endif
    return Opt.y + Opt.cy + m_cyLinePadding;
}

int CVeLyric::ItmIndexFromY(float y) const noexcept
{
    if (IsEmpty())
        return -1;
    if (m_bItemAnDelay)
    {
        for (int i = (int)m_vItem.size() - 1; i >= 0; --i)
        {
            if (y > m_vItem[i].y - m_cyLinePadding)
                return i;
        }
        return 0;
    }
    else
    {
        const auto it = std::lower_bound(m_vItem.begin(), m_vItem.end(), y,
            [=](const ITEM& r, float f) { return r.y - m_cyLinePadding < f; });
        if (it == m_vItem.end())
            return -1;
        if (it == m_vItem.begin())
            return 0;
        else
            return (int)std::distance(m_vItem.begin(), it - 1);
    }
}

void CVeLyric::ItmInvalidate(int idx) noexcept
{
    Invalidate(ItmGetRect(idx));
}

void CVeLyric::MiBeginScrollExpand(bool bEnlarge) noexcept
{
    const auto bWake = !IsValid();
    if (!m_bScrollExpand)
    {
        m_bScrollExpand = true;
        if (m_bSeEnlarging = bEnlarge)
            m_msScrollExpand = 0.f;
        else
            m_msScrollExpand = DurationScrollExpand;
    }
    if (bWake)
        GetWindow().KctWake();
}

void CVeLyric::ItmDelayPrepare(int idxCenter, float dy) noexcept
{
    float y;
    m_bItemAnDelay = true;// 马上要启动滚动条时间线，无需KctWake
    m_bDelayScrollUp = (dy > 0.f);
    int i;
    const auto& Curr = m_vItem[idxCenter];
    // 当前（含）以上
    y = ItmGetCurrentItemTarget() - Curr.cy / 2.f + Curr.cy + m_cyLinePadding;
    m_idxDelayBegin = 0;
    m_cCurrDelay = 0;
    for (int i = idxCenter; i >= 0; --i)
    {
        ++m_cCurrDelay;
        auto& e = m_vItem[i];
        y -= (e.cy + m_cyLinePadding);
        e.yAnDelayDst = y;
        e.yAnDelaySrc = e.y;
        e.msDelay = e.msAnDelay = 0.f;
        if (y - m_cyLinePadding <= 0.f)
        {
            m_idxDelayBegin = i;
            break;
        }
    }
    // 当前以下
    y = Curr.yAnDelayDst + Curr.cy + m_cyLinePadding;
    m_idxDelayEnd = (int)m_vItem.size() - 1;
    for (i = idxCenter + 1; i < (int)m_vItem.size(); ++i)
    {
        ++m_cCurrDelay;
        auto& e = m_vItem[i];
        e.yAnDelayDst = y;
        e.yAnDelaySrc = e.y;
        e.msDelay = e.msAnDelay = 0.f;
        y += (e.cy + m_cyLinePadding);
        if (y >= GetHeight())
        {
            m_idxDelayEnd = i;
            break;
        }
    }
    if (m_bDelayScrollUp)
    {
        m_yMinMaxDelayPos = m_vItem[m_idxDelayBegin].yAnDelaySrc;
        m_idxDelaySavedEnd = m_idxDelayBegin;
    }
    else
    {
        m_yMinMaxDelayPos = m_vItem[m_idxDelayEnd].yAnDelaySrc;
        m_idxDelaySavedEnd = m_idxDelayEnd;
    }
}

void CVeLyric::ItmDelayComplete() noexcept
{
    m_idxDelayBegin = m_idxDelayEnd = -1;
    m_bItemAnDelay = false;
}

bool CVeLyric::ItmIsDelayEnd(int idx) noexcept
{
    const auto& e = m_vItem[idx];
    if (m_cCurrDelay < 0)
        return true;
    const auto dt = std::clamp(
        DurationItemDelay / m_cCurrDelay,
        DurationItemDelayMinimum,
        DurationItemDelayMaximum);
    const auto i = m_bDelayScrollUp ?
        idx - m_idxDelaySavedEnd :
        m_idxDelaySavedEnd - idx;
    return e.msDelay >= dt * i;
}

LRESULT CVeLyric::OnEvent(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (uMsg)
    {
    case WM_PAINT:
    {
        Dui::PAINTINFO ps;
        BeginPaint(ps, wParam, lParam);
        if (m_idxTop >= 0 && !m_vItem.empty())
        {
            m_pRenderer->LrBeginDraw();
            for (int i = m_idxTop; i < (int)m_vItem.size(); ++i)
            {
                if (ItmPaint(i) > GetHeight())
                    break;
            }
            m_pRenderer->LrEndDraw();
        }
        DbgDrawFrame();
        EndPaint(ps);
    }
    return 0;

    case WM_MOUSEMOVE:
    {
        if (m_vItem.empty())
            break;
        const auto& pt = LpPoint(lParam);
        int idx = ItmHitTest(pt);
        if (idx != m_idxHot)
        {
            std::swap(idx, m_idxHot);
            bool b{};
            if (idx >= 0)
                b = m_vItem[idx].OnKillHot();
            if (m_idxHot >= 0)
                b |= m_vItem[m_idxHot].OnSetHot();
            if (b)
            {
                m_bAnItemBack = true;
                GetWindow().KctWake();
            }
        }
    }
    return 0;

    case WM_MOUSELEAVE:
    {
        if (m_vItem.empty())
            break;
        int idx = -1;
        if (idx != m_idxHot)
        {
            std::swap(idx, m_idxHot);
            if (idx >= 0)
            {
                if (m_vItem[idx].OnKillHot())
                {
                    m_bAnItemBack = true;
                    GetWindow().KctWake();
                }
            }
        }
    }
    return 0;

    case WM_MOUSEWHEEL:
    {
        if (m_vItem.empty())
            break;
        if (!MiIsManualScroll())
            MiBeginScrollExpand(true);
        ItmDelayComplete();
        ScrManualScrolling();
        m_SB.GetScrollView().OnMouseWheel2(float(-GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA));
        GetWindow().KctWake();
    }
    return 0;

    case WM_LBUTTONDOWN:
    {
        SetFocus();
        if (m_vItem.empty())
            break;
        const auto& pt = LpPoint(lParam);
        int idx = ItmHitTest(pt);
        if (GetAsyncKeyState(VK_CONTROL) & 0x8000)
        {
            if (idx >= 0)
                m_idxMark = idx;
        }
        else if (GetAsyncKeyState(VK_SHIFT) & 0x8000)
        {
            if (m_idxMark < 0 || idx < 0)
                break;
            const int idx0 = std::min(m_idxMark, idx);
            const int idx1 = std::max(m_idxMark, idx);
            int i = 0;
            for (; i < idx0; ++i)
            {
                if (m_vItem[i].bSelected)
                {
                    m_vItem[i].bSelected = false;
                    ItmInvalidate(i);
                }
            }
            for (; i <= idx1; ++i)
            {
                if (!m_vItem[i].bSelected)
                {
                    m_vItem[i].bSelected = true;
                    ItmInvalidate(i);
                }
            }
            for (; i < (int)m_vItem.size(); ++i)
            {
                if (m_vItem[i].bSelected)
                {
                    m_vItem[i].bSelected = false;
                    ItmInvalidate(i);
                }
            }
            break;
        }
        else
        {
            if (idx >= 0)
                m_idxMark = idx;
            EckCounter((int)m_vItem.size(), i)
            {
                if (m_vItem[i].bSelected)
                {
                    m_vItem[i].bSelected = false;
                    ItmInvalidate(i);
                }
            }
        }

        if (idx >= 0)
            if (!m_vItem[idx].bSelected)
            {
                m_vItem[idx].bSelected = true;
                ItmInvalidate(idx);
            }
    }
    return 0;

    case WM_KEYDOWN:
    {
        if (m_vItem.empty())
            break;
        if (wParam == VK_ESCAPE)
        {
            if (MiIsManualScroll())
            {
                m_tMouseIdle = 0;
                KillTimer(IDT_MOUSEIDLE);
                ScrAutoScrolling();
            }
        }
        else if (wParam == 'A' && (GetKeyState(VK_CONTROL) & 0x8000))
        {
            EckCounter((int)m_vItem.size(), i)
            {
                if (!m_vItem[i].bSelected)
                {
                    m_vItem[i].bSelected = true;
                    Invalidate();
                }
            }
        }
    }
    return 0;

    case WM_NOTIFY:
    {
        if ((Dui::CElement*)wParam == &m_SB)
        {
            switch (((Dui::ELENMHDR*)lParam)->uNotify)
            {
            case Dui::ENC_SCROLL:
            {
                if (!MiIsManualScroll())
                    MiBeginScrollExpand(true);
                ItmDelayComplete();
                ScrManualScrolling();
                m_SB.GetScrollView().InterruptAnimation();
                ScrDoItemScroll(m_SB.GetTrackPosition());
                ItmReCalculateTop();
                Invalidate();
            }
            return true;
            }
        }
    }
    return 0;

    case WM_TIMER:
    {
        if (wParam == IDT_MOUSEIDLE)
        {
            if (m_vItem.empty())
                break;
            m_tMouseIdle -= TE_MOUSEIDLE;
            if (m_tMouseIdle <= 0)
            {
                m_tMouseIdle = 0;
                KillTimer(IDT_MOUSEIDLE);
                ScrAutoScrolling();
            }
        }
    }
    return 0;

    case WM_SIZE:
    {
        m_pRenderer->LrSetViewSize(GetWidth(), GetHeight());

        ItmDelayComplete();
        ItmLayout();
        Kw::Rect rc;
        rc.left = GetWidth() - m_SB.GetWidth();
        rc.top = 0;
        rc.right = rc.left + m_SB.GetWidth();
        rc.bottom = rc.top + GetHeight();
        m_SB.SetRect(rc);
        m_SB.GetScrollView().SetViewSize(GetHeight());
        if (!IsEmpty())
        {
            if (MiIsManualScroll())
                ScrFixItemPosition();
            else
            {
                const auto idxCurr = m_idxCurr < 0 ? 0 : m_idxCurr;
                const auto& CurrItem = m_vItem[idxCurr];
                float y = ItmGetCurrentItemTarget() - CurrItem.cy / 2.f
                    + CurrItem.cy + m_cyLinePadding;
                for (int i = idxCurr; i >= 0; --i)
                {
                    auto& e = m_vItem[i];
                    y -= (e.cy + m_cyLinePadding);
                    e.y = e.yNoDelay = y;
                }
                m_SB.SetTrackPosition(-m_vItem.front().y);
                y = CurrItem.yNoDelay + CurrItem.cy + m_cyLinePadding;
                for (int i = idxCurr + 1; i < (int)m_vItem.size(); ++i)
                {
                    auto& e = m_vItem[i];
                    e.y = e.yNoDelay = y;
                    y += (e.cy + m_cyLinePadding);
                }
            }
            ItmReCalculateTop();
        }
    }
    break;

    case WM_STYLECHANGED:
        if (GetStyle() ^ wParam)
            SetTheme(TmDefaultTheme(TmIsDarkMode()).Get());
        return 0;

    case WM_SETFONT:
        // TODO: 无效化缓存
        break;

    case WM_CREATE:
    {
        __super::OnEvent(uMsg, wParam, lParam);

        GetWindow().KctRegisterTimeLine(this);

        SetTheme(TmDefaultTheme(TmIsDarkMode()).Get());

        m_pRenderer = std::make_unique<CLyricRendererD2D>();
        m_pRenderer->LrInitialize(this);

        m_SB.Create({}, Dui::DES_VISIBLE, 0, 0, 0, 0, 0, this);
        m_SB.SccSetCallback([](const Dui::IScrollController::SCC_CALLBACK_DATA& Data)
            {
                ((CVeLyric*)Data.pUser)->ScrAnimationCallback(Data);
            }, this);
    }
    return 0;

    case WM_DESTROY:
        m_vItem.clear();
        break;
    }
    return __super::OnEvent(uMsg, wParam, lParam);
}

HRESULT CVeLyric::LrcSetCurrentLine(int idxCurr) noexcept
{
    if (idxCurr < 0)
        return E_BOUNDS;
    if (m_idxCurr == idxCurr)
        return S_FALSE;
    if (idxCurr >= (int)m_vItem.size())
        return E_BOUNDS;
    const int idxPrev = m_idxCurr;
    m_idxCurr = idxCurr;
    if (MiIsManualScroll())
    {
        if (idxPrev >= 0)
            ItmInvalidate(idxPrev);
        if (m_idxCurr >= 0)
            ItmInvalidate(m_idxCurr);
    }
    else
    {
        m_bEnlarging = true;
        m_idxPrevAnItem = idxPrev;
        m_idxCurrAnItem = m_idxCurr;
        const auto& e = m_vItem[m_idxCurr];
        const auto dy = (e.yNoDelay + e.cy / 2.f) - ItmGetCurrentItemTarget();
        m_SB.GetScrollView().InterruptAnimation();
        m_SB.GetScrollView().SmoothScrollDelta(dy);
        ItmDelayPrepare(m_idxCurr, dy);
        GetWindow().KctWake();
    }
    return S_OK;
}

HRESULT CVeLyric::LrcInitialize(RefPtr<Lyric::CLyric> pLyric) noexcept
{
    m_pLyric = pLyric;
    m_pRenderer->LrSetItemCount(m_pLyric->MgGetLineCount());

    ItmDelayComplete();
    m_idxTop = -1;
    m_idxHot = -1;
    m_idxMark = -1;
    m_idxCurr = -1;
    m_idxPrevAnItem = -1;
    m_idxCurrAnItem = -1;
    m_idxDelaySavedEnd = -1;
    m_cCurrDelay = 0;

    m_fAnValue = 1.f;
    m_bAnItemBack = false;
    m_bEnlarging = false;
    m_bScrollExpand = false;
    m_msScrollExpand = 0.f;
    m_kScrollExpand = 1.f;

    m_tMouseIdle = 0;
    KillTimer(IDT_MOUSEIDLE);

    m_SB.GetScrollView().InterruptAnimation();
    ItmLayout();
    if (!IsEmpty())
    {
        ScrFixItemPosition();
        ItmReCalculateTop();
        ScrAutoScrolling();
    }

    Invalidate();
    return S_OK;
}

void CVeLyric::LrcClear() noexcept
{
    m_pLyric.Clear();
    m_vItem.clear();
    m_idxTop = -1;
    m_idxHot = -1;
    m_idxMark = -1;
    m_idxCurr = -1;
    m_idxPrevAnItem = -1;
    m_idxCurrAnItem = -1;
    m_fAnValue = 1.f;
    m_bEnlarging = false;
    Invalidate();
}

void CVeLyric::SetTextFormatTranslation(IDWriteTextFormat* pTf) noexcept
{
    m_pTfTranslation = pTf;
}

void CVeLyric::TlTick(int iMs) noexcept
{
    bool bAn{};
    int i = (m_bDelayScrollUp ? 0 : (int)m_vItem.size() - 1);
    for (; i >= 0 && i < (int)m_vItem.size(); (m_bDelayScrollUp ? ++i : --i))
    {
        auto& e = m_vItem[i];
        if (e.bAnBack)
        {
            e.bAnBack = e.ecBack.Tick((float)iMs, DurationSelectionBack);
            if (e.bAnBack &&
                (e.bAnBackEnlarge ? e.ecBack.K < 0.01f : e.ecBack.K >= 0.99f))
                e.bAnBack = false;
            ItmInvalidate(i);
            if (e.bAnBack)
                bAn = true;
        }
        if (m_bItemAnDelay && ItmInDelayRange(i))
            if (ItmIsDelayEnd(i))
            {
                const auto j = m_bDelayScrollUp ?
                    i - m_idxDelaySavedEnd :
                    m_idxDelaySavedEnd - i;

                e.msAnDelay += iMs;
                auto k = eck::Easing::OutExpo(
                    e.msAnDelay,
                    0.f,
                    1.f,
                    DurationDelay + (j * 30));
                if (fabs(e.y - e.yAnDelayDst) < 0.4f &&// 动画结束
                    ((m_bDelayScrollUp ? m_idxDelayBegin : m_idxDelayEnd) == i))
                {
                    k = 1.f;
                    e.msDelay = 0.f;
                    e.msAnDelay = 0.f;
                    if (m_bDelayScrollUp)
                    {
                        EckAssert(m_idxDelayBegin == i);
                        ++m_idxDelayBegin;
                    }
                    else
                    {
                        EckAssert(m_idxDelayEnd == i);
                        --m_idxDelayEnd;
                    }
                    if (m_idxDelayEnd < m_idxDelayBegin)
                        ItmDelayComplete();
                }
                auto rc = ItmGetRect(i);
                e.y = e.yAnDelaySrc + (e.yAnDelayDst - e.yAnDelaySrc) * k;
                rc.top = std::min(rc.top, e.y);
                rc.bottom = std::max(rc.bottom, e.y + e.cy);
                Invalidate(rc);
            }
            else
                e.msDelay += iMs;
    }
    m_bAnItemBack = bAn;
    if (m_bItemAnDelay)
        ItmReCalculateTop();
}

void CVeLyric::ScrAutoScrolling() noexcept
{
    if (m_idxCurr != m_idxCurrAnItem && m_idxCurrAnItem >= 0)
    {
        m_idxPrevAnItem = m_idxCurrAnItem;
        m_idxCurrAnItem = m_idxCurr;
        m_bEnlarging = true;
    }
    const auto& CurrItem = m_idxCurr < 0 ? m_vItem.front() : m_vItem[m_idxCurr];
    const auto dy = (CurrItem.yNoDelay + CurrItem.cy / 2.f) - ItmGetCurrentItemTarget();
    m_SB.GetScrollView().InterruptAnimation();
    m_SB.GetScrollView().SmoothScrollDelta(dy);
    MiBeginScrollExpand(false);
    ItmDelayPrepare((m_idxCurr >= 0) ? m_idxCurr : 0, dy);
    GetWindow().KctWake();
}

void CVeLyric::ItmLayout() noexcept
{
    const float cx = GetWidth(), cy = GetHeight();
    if (cx <= 0.f || cy <= 0.f)
    {
        m_SB.SetRange(0, 0);
        return;
    }
    m_vItem.clear();
    if (!m_pLyric || !m_pLyric->MgGetLineCount())
    {
        m_SB.SetRange(0, 0);
        return;
    }

    const auto cLrc = m_pLyric->MgGetLineCount();
    const auto yInit = (float)-m_SB.GetTrackPosition();
    DWRITE_TEXT_METRICS tm;

    float y = yInit;

    const float cxMax = (cx - m_cxyItemMargin * 2.f) / m_kMaxScale;

    m_vItem.resize(cLrc);

    EckCounter(cLrc, i)
    {
        auto& e = m_vItem[i];
        const auto& Line = m_pLyric->MgAtLine(i);

        e.bCacheValid = true;
        e.y = y;
        e.yNoDelay = y;
        e.cx = 0.f;
        e.cy = 0.f;
        e.cxMain = 0.f;
        e.cxTranslation = 0.f;

        // -- Main

        eck::g_pDwFactory->CreateTextLayout(
            Line.pszLrc, Line.cchLrc,
            GetTextFormat().Get(),
            cxMax, cy,
            e.pTlMain.AtClear());
        if (e.pTlMain)
        {
            e.pTlMain->GetMetrics(&tm);
            e.cxMain = tm.width;
            e.cx = std::max(e.cx, tm.width);
            e.cy += tm.height;
        }

        // -- Translation

        if (Line.pszTranslation && Line.cchTranslation)
        {
            eck::g_pDwFactory->CreateTextLayout(
                Line.pszTranslation, Line.cchTranslation,
                m_pTfTranslation.Get(),
                cxMax, cy,
                e.pTlTranslation.AtClear());
            if (e.pTlTranslation)
            {
                e.pTlTranslation->GetMetrics(&tm);
                e.cxTranslation = tm.width;
                e.cx = std::max(e.cx, tm.width);
                e.cy += (tm.height + m_dMainToTranslation);
            }
        }

        // --

        e.cx *= m_kMaxScale;
        e.cy *= m_kMaxScale;
        e.cx += (m_cxyItemMargin * 2.f);
        e.cy += (m_cxyItemMargin * 2.f);

        switch (m_eAlignH)
        {
        case eck::Alignment::Near:
            e.x = 0.f;
            break;
        case eck::Alignment::Center:
            e.x = (cx - e.cx) / 2.f;
            break;
        case eck::Alignment::Far:
            e.x = cx - e.cx;
            break;
        }
        y += (e.cy + m_cyLinePadding);
    }

    m_SB.SetRange(
        -cy / 3.f - m_vItem.front().cy,
        y - yInit - m_cyLinePadding + cy / 3.f * 2.f);
    m_SB.SetPage(cy);
    m_SB.SetVisible(m_SB.GetScrollView().IsVisible());
}

void CVeLyric::ScrManualScrolling() noexcept
{
    MiBeginDetect();
    m_bEnlarging = false;
    m_idxPrevAnItem = -1;
    m_fAnValue = m_kMaxScale;
}

void CVeLyric::ScrDoItemScroll(float fPos) noexcept
{
    float y = -fPos;
    auto& Front = m_vItem.front();
    Front.yNoDelay = y;
    if (!(m_bItemAnDelay && ItmInDelayRange(0)))
        Front.y = y;
    for (int i = 1; i < (int)m_vItem.size(); ++i)
    {
        const auto& Prev = m_vItem[i - 1];
        y += (Prev.cy + m_cyLinePadding);
        if (!(m_bItemAnDelay && ItmInDelayRange(i)))
            m_vItem[i].y = y;
        m_vItem[i].yNoDelay = y;
    }
}

void CVeLyric::ScrFixItemPosition() noexcept
{
    const auto& e = m_vItem.front();
    const auto iRealPos = (int)-e.y;
    if (iRealPos < m_SB.GetMinimum())
        ScrDoItemScroll(m_SB.GetTrackPosition());
    else if (iRealPos > m_SB.GetScrollView().GetMaxWithPage())
        ScrDoItemScroll(m_SB.GetTrackPosition());
}


bool CVeLyric::ITEM::OnSetHot() noexcept
{
    bAnBackEnlarge = true;
    ecBack.Start(1.f, 0.f, bAnBack);
    if (!bAnBack)
    {
        bAnBack = true;
        return true;
    }
    return false;
}

bool CVeLyric::ITEM::OnKillHot() noexcept
{
    bAnBackEnlarge = false;
    ecBack.Start(0.f, 1.f, bAnBack);
    if (!bAnBack)
    {
        bAnBack = true;
        return true;
    }
    return false;
}