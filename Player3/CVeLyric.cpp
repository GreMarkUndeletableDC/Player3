#include "pch.h"
#include "CVeLyric.h"
#include "CLyricRendererD2D.h"

enum
{
    IDT_MOUSEIDLE = 1001,
    TE_MOUSEIDLE = 500,
    T_MOUSEIDLEMAX = 4500,
};

static constexpr float DurationSelectionBack{ 300.f };  // 歌词选中背景动画时长
static constexpr float DurationScrollExpand{ 200.f };   // 滚动展开动画时长
static constexpr float DurationDelay{ 500.f };          // 每个项目的延迟动画时长

static constexpr float DurationItemDelay{ 350.f };      // 基准延迟间隔，所有动画在此时间内启动完毕
static constexpr float DurationItemDelayMaximum{ 70.f };
static constexpr float DurationItemDelayMinimum{ 12.f };
static constexpr float ItemDelayEpsilon{ 0.25f };
static constexpr float ItemBackAnimationEpsilon{ 0.01f };
static constexpr float ItemDelayCoefficient{ 30.f };
static constexpr float ItemDelayDamping{ 10.f };
static constexpr float ItemDelayCarryRate{ ItemDelayDamping / DurationDelay };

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

    auto fPos = Data.fPos;
    if (Data.bEndAnimation && m_bAnItemDelay)
    {
        m_SB.SetTrackPosition(m_fAutoScrollTarget);
        fPos = sv.GetPosition();
    }
    ScrDoItemScroll(fPos);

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
    if (m_bAnItemDelay)
        return;
    if (IsEmpty())
    {
        m_idxTop = -1;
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
    if (m_bAnItemDelay)
    {
        for (int i = 0; i < (int)m_vItem.size(); ++i)
        {
            if (eck::PointInRect(ItmGetRect(i), pt))
                return i;
        }
        return -1;
    }

    for (int i = std::max(m_idxTop, 0); i < (int)m_vItem.size(); ++i)
    {
        const auto rc = ItmGetRect(i);
        if (eck::PointInRect(rc, pt))
            return i;
        if (rc.top > GetHeight())
            break;
    }
    return -1;
}

void CVeLyric::ItmPaint(int idx) noexcept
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
                e.bAnDelay ? D2D1::ColorF::Green : D2D1::ColorF::Red }));
    }
#endif
}

int CVeLyric::ItmIndexFromY(float y) const noexcept
{
    EckAssert(!m_bAnItemDelay);
    const auto it = std::lower_bound(m_vItem.begin(), m_vItem.end(), y,
        [=](const ITEM& r, float f) { return r.y - m_cyLinePadding < f; });
    if (it == m_vItem.end())
        return -1;
    if (it == m_vItem.begin())
        return 0;
    return (int)std::distance(m_vItem.begin(), it - 1);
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

void CVeLyric::ItmPrepareDelay(int idxCenter, float fPos) noexcept
{
    const auto dy = fPos - m_SB.GetTrackPosition();
    if (dy == 0.f)
        return;
    const auto cItem = (int)m_vItem.size();
    const auto cyView = GetHeight();
    int idxBegin = idxCenter;
    while (idxBegin > 0)
    {
        if (m_vItem[idxBegin].yNoDelay - dy < m_cyLinePadding)
            break;
        --idxBegin;
    }
    int idxEnd = idxCenter;
    while (idxEnd + 1 < cItem)
    {
        const auto& e = m_vItem[++idxEnd];
        if (e.yNoDelay - dy + e.cy + m_cyLinePadding >= cyView)
            break;
    }

    const auto dt = std::clamp(
        DurationItemDelay / (idxEnd - idxBegin + 1),
        DurationItemDelayMinimum,
        DurationItemDelayMaximum);
    const auto dyWave =
        (m_bAnItemDelay ? m_fAutoScrollTarget : m_SB.GetTrackPosition()) - fPos;
    const auto kCarryDecay =
        m_bAnItemDelay ? expf(-ItemDelayCarryRate * m_msAnDelay) : 0.f;
    float y = -fPos;
    for (int i = 0; i < cItem; ++i)
    {
        auto& e = m_vItem[i];
        float vyCarry{};
        if (e.bAnDelay)
        {
            const auto s = e.veAnCarry + ItemDelayCarryRate * e.dAnCarry;
            vyCarry = (e.veAnCarry - ItemDelayCarryRate * m_msAnDelay * s) * kCarryDecay;
            const auto q = e.kAnDamping * std::max(0.f, m_msAnDelay - e.msDelay);
            vyCarry += m_dItemDelayWave * e.kAnDamping * q * expf(-q);
        }

        const auto k = std::clamp(i, idxBegin, idxEnd);
        const auto j = dyWave < 0.f ? (k - idxBegin) : (idxEnd - k);
        e.msDelay = dt * j;
        e.kAnDamping = ItemDelayDamping / (DurationDelay + j * ItemDelayCoefficient);
        e.yAnDst = y;
        e.dAnCarry = e.y - (y - dyWave);
        e.veAnCarry = vyCarry;
        e.bAnDelay = true;
        y += e.cy + m_cyLinePadding;
    }
    m_dItemDelayWave = dyWave;
    m_msAnDelay = 0.f;
    m_bAnItemDelay = true;
}

void CVeLyric::ItmCancelDelay() noexcept
{
    if (!m_bAnItemDelay)
        return;
    for (auto& e : m_vItem)
    {
        e.bAnDelay = false;
        e.y = e.yNoDelay;
    }
    m_bAnItemDelay = false;
    ItmReCalculateTop();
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
            const auto cy = GetHeight();
            for (int i = m_bAnItemDelay ? 0 : m_idxTop; i < (int)m_vItem.size(); ++i)
            {
                const auto& e = m_vItem[i];
                if (e.y >= cy)
                {
                    if (!m_bAnItemDelay)
                        break;
                }
                else if (e.y + e.cy > 0.f)
                    ItmPaint(i);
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
        const auto bDelay = m_bAnItemDelay;
        ItmCancelDelay();
        ScrManualScrolling();
        m_SB.GetScrollView().OnMouseWheel2(float(-GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA));
        if (bDelay)
            Invalidate();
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
                ItmCancelDelay();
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

        ItmCancelDelay();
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
        ScrScrollToItem(m_idxCurr);
    }
    return S_OK;
}

HRESULT CVeLyric::LrcInitialize(RefPtr<Lyric::CLyric> pLyric) noexcept
{
    m_pLyric = pLyric;
    m_pRenderer->LrSetItemCount(m_pLyric->MgGetLineCount());

    ItmCancelDelay();
    m_idxTop = -1;
    m_idxHot = -1;
    m_idxMark = -1;
    m_idxCurr = -1;
    m_idxPrevAnItem = -1;
    m_idxCurrAnItem = -1;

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
    m_SB.GetScrollView().InterruptAnimation();
    m_pLyric.Clear();
    m_vItem.clear();
    m_bAnItemDelay = false;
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

void CVeLyric::TlTick(int ms) noexcept
{
    if (m_bAnItemDelay)
        m_msAnDelay += ms;
    const auto kCarryDecay =
        m_bAnItemDelay ? expf(-ItemDelayCarryRate * m_msAnDelay) : 0.f;
    bool bAnBack{}, bAnDelay{};
    EckCounter((int)m_vItem.size(), i)
    {
        auto& e = m_vItem[i];
        if (e.bAnBack)
        {
            e.bAnBack = e.ecBack.Tick((float)ms, DurationSelectionBack);
            if (e.bAnBack &&
                (e.bAnBackEnlarge ?
                    e.ecBack.K < ItemBackAnimationEpsilon :
                    e.ecBack.K >= (1.f - ItemBackAnimationEpsilon)))
                e.bAnBack = false;
            ItmInvalidate(i);
            if (e.bAnBack)
                bAnBack = true;
        }
        if (e.bAnDelay)
        {
            // 打断时运动分为两部分
            //   Carry指在打断瞬间从上一轮动画中继承的位置+速度
            //   Wave指新目标带来的位移
            // 设想一个瞬间：项目X当前在Y=140，上一轮动画目标为Y=100，
            // 被当前动画打断，新目标为Y=40，在此瞬间：
            //   Carry = 140 - 100 = 40，离旧目标还有40
            //   Wave = 100 - 40 = 60，新旧目标距离60
            // 则原有位置不变，开始时Wave速度为0（msDelay未被时钟衰减完毕），Carry速度不变，
            // 总速度为Carry速度，随着时钟前进，Carry以固定的阻尼系数衰减至0，Wave的msDelay
            // 计时完毕后从0开始加速
            // 总体：当前位置 = 目标Y + Carry位移 + Wave位移
            //
            const auto s = e.veAnCarry + ItemDelayCarryRate * e.dAnCarry;
            const auto dyCarry = (e.dAnCarry + s * m_msAnDelay) * kCarryDecay;
            const auto q = e.kAnDamping * std::max(0.f, m_msAnDelay - e.msDelay);
            const auto dyWave = -m_dItemDelayWave * (1.f + q) * expf(-q);
            auto y = e.yAnDst + (dyCarry + dyWave);

            const auto t = eck::Absolute(dyWave) + eck::Absolute(dyCarry) +
                eck::Absolute(s) * kCarryDecay / ItemDelayCarryRate;
            if (eck::FloatEqual(e.yNoDelay, e.yAnDst, ItemDelayEpsilon) &&
                t <= ItemDelayEpsilon)
            {
                e.bAnDelay = false;
                y = e.yAnDst;
            }
            if (y != e.y)
            {
                auto rc = ItmGetRect(i);
                e.y = y;
                rc.top = std::min(rc.top, e.y);
                rc.bottom = std::max(rc.bottom, e.y + e.cy);
                if (rc.bottom > 0.f && rc.top < GetHeight())
                    Invalidate(rc);
            }
            bAnDelay |= e.bAnDelay;
        }
    }
    m_bAnItemBack = bAnBack;
    if (m_bAnItemDelay && !bAnDelay)
    {
        m_bAnItemDelay = false;
        ItmReCalculateTop();
    }
}

void CVeLyric::ScrAutoScrolling() noexcept
{
    if (m_idxCurr != m_idxCurrAnItem && m_idxCurrAnItem >= 0)
    {
        m_idxPrevAnItem = m_idxCurrAnItem;
        m_idxCurrAnItem = m_idxCurr;
        m_bEnlarging = true;
    }
    MiBeginScrollExpand(false);
    ScrScrollToItem(m_idxCurr < 0 ? 0 : m_idxCurr);
}

void CVeLyric::ScrScrollToItem(int idx) noexcept
{
    const auto& e = m_vItem[idx];
    auto& sv = m_SB.GetScrollView();
    const auto fPos = sv.GetPosition();
    const auto dy = (e.yNoDelay + e.cy / 2.f) - ItmGetCurrentItemTarget();
    const auto fTarget = sv.IsValid() ?
        std::clamp(fPos + dy, sv.GetMinimum(), sv.GetMaxWithPage()) : sv.GetMinimum();
    if (!m_bAnItemDelay || fTarget != m_fAutoScrollTarget)
        ItmPrepareDelay(idx, fTarget);
    m_fAutoScrollTarget = fTarget;
    sv.InterruptAnimation();
    sv.SmoothScrollDelta(fTarget - fPos);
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
    for (auto& e : m_vItem)
    {
        if (!e.bAnDelay)
            e.y = y;
        e.yNoDelay = y;
        y += e.cy + m_cyLinePadding;
    }
}

void CVeLyric::ScrFixItemPosition() noexcept
{
    const auto fPos = m_SB.GetTrackPosition();
    if (-m_vItem.front().y != fPos)
        ScrDoItemScroll(fPos);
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