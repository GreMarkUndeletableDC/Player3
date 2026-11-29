#include "pch.h"
#include "CPlayPageAnimator.h"

void CPlayPageAnimator::PostRender(Dui::COMP_RENDER_INFO& cri) noexcept
{
    cri.pDC->DrawBitmap(
        cri.pBitmap,
        cri.rcDst,
        1.f,
        GetInterpolationMode(),
        cri.rcSrc,
        AtMatrixD2D());
    if (m_BitmapOverlay.Get())
    {
        m_BitmapOverlay.Draw(
            cri.pDC,
            cri.rcDst,
            GetOpacity(),
            GetInterpolationMode(),
            AtMatrixD2D());

        auto cr = eck::ArgbToD2DColorF(m_crOverlay);
        cr.a *= (1.f - GetOpacity());
        const auto pBrush = GetElement()->GetWindow().CcSetBrushColor(cr);
        cri.pDC->FillRectangle(cri.rcDst, pBrush);
    }
}

void CPlayPageAnimator::PpaStart() noexcept
{
    ECKBOOLNOT(m_bAnReverse);
    const auto kBegin = m_bAnReverse ? 0.f : 1.f;
    const auto kEnd = m_bAnReverse ? 1.f : 0.f;
    m_Curve.Start(kBegin, kEnd, m_bAnActive);
    EckCounter(4, i)
    {
        m_CornerCurve[i].Start(kBegin, kEnd, m_bCornerAnActive[i]);
        m_bCornerAnActive[i] = true;
    }
    m_bAnActive = true;
}

void CPlayPageAnimator::PpaEnd() noexcept
{
    m_bAnActive = false;
    RtlZeroMemory(m_bCornerAnActive, sizeof(m_bCornerAnActive));
}

bool CPlayPageAnimator::PpaTick(float ms) noexcept
{
    constexpr float MinimumDistance = 0.4f;
    constexpr float MaximumDuration = 700.f;
    constexpr float OverlayOpacityDuration = 150.f;

    constexpr float Duration[]
    {
        MaximumDuration,
        MaximumDuration * 5 / 6,
        MaximumDuration * 5 / 6,
        MaximumDuration * 4 / 6,
    };
    constexpr float DurationR[]
    {
        MaximumDuration * 4 / 6,
        MaximumDuration * 8 / 9,
        MaximumDuration * 5 / 6,
        MaximumDuration,
    };
    if (!(m_bAnActive = m_Curve.Tick((float)ms, MaximumDuration)))
        return false;

    const auto kOverlay = std::clamp(
        m_Curve.Time / OverlayOpacityDuration, 0.f, 1.f);
    SetOpacity(m_bAnReverse ? (1.f - kOverlay) : kOverlay);

    Kw::Vector2 pt[4];
    const Kw::Vector2 ptMini[]
    {
        { m_rcMini.left,   m_rcMini.top     },
        { m_rcMini.right,  m_rcMini.top     },
        { m_rcMini.left,   m_rcMini.bottom  },
        { m_rcMini.right,  m_rcMini.bottom  },
    };
    const Kw::Vector2 ptLarge[]
    {
        { m_rcLarge.left,  m_rcLarge.top    },
        { m_rcLarge.right, m_rcLarge.top    },
        { m_rcLarge.left,  m_rcLarge.bottom },
        { m_rcLarge.right, m_rcLarge.bottom },
    };
    const auto pDuration = m_bAnReverse ? DurationR : Duration;
    bool bStillRunning{};
    EckCounter(4, i)
    {
        m_bCornerAnActive[i] = m_CornerCurve[i].Tick((float)ms, pDuration[i]);
        pt[i] = eck::PointFromLineScale(ptMini[i], ptLarge[i], m_CornerCurve[i].K);

        if (m_bCornerAnActive[i])
            if (m_bAnReverse)
            {
                if (eck::Absolute(ptLarge[i].x - pt[i].x) > MinimumDistance ||
                    eck::Absolute(ptLarge[i].y - pt[i].y) > MinimumDistance)
                    bStillRunning = true;
            }
            else
            {
                if (eck::Absolute(ptMini[i].x - pt[i].x) > MinimumDistance ||
                    eck::Absolute(ptMini[i].y - pt[i].y) > MinimumDistance)
                    bStillRunning = true;
            }
    }

    eck::CalculateDistortMatrix(ptLarge, pt, *AtMatrix());
    eck::CalculateDistortMatrix(pt, ptLarge, *AtMatrixR());
    return bStillRunning;
}