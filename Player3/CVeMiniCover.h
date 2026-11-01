#pragma once
#include "CVeBase.h"

class CVeMiniCover final : public CVeBase, public eck::ITimeLine
{
private:
    eck::EasingCurve<eck::Easing::FOutCubic> m_ec{};

    int m_msLastInterval{};

    bool m_bHover{};
    bool m_bLBtnDown{};
    bool m_bAnActive{};

    bool m_bEnableBlur{ true };

    void OnPaint(const Dui::PAINTINFO& ps) noexcept;
public:
    LRESULT OnEvent(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept override;

    void TlTick(int ms) noexcept override;
    bool TlIsValid() noexcept override { return m_bAnActive; }
    int TlGetCurrentInterval() const noexcept override { return m_msLastInterval; }

    EckInlineCe void SetEnableBlur(bool b) noexcept { m_bEnableBlur = b; }
    EckInlineNdCe bool GetEnableBlur() const noexcept { return m_bEnableBlur; }
};