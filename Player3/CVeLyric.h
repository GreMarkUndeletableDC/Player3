#pragma once
#include "CLyricRendererBase.h"

class CVeLyric final : public Dui::CElement, public eck::ITimeLine
{
    // Mi = Mouse Idle
    // Itm = Item
    // Scr = Scroll
public:
    const static inline UINT IdCrText = Dui::TmNextResourceId();
    const static inline UINT IdCrTextActive = Dui::TmNextResourceId();

    constexpr static ARGB
        CrlText = 0xEE'111111,
        CrlTextActive = 0xFF'000000,
        CrdText = 0xEE'D0D0D0,
        CrdTextActive = 0xFF'FFFFFF;

    enum : BYTE
    {
        SsNormal,
        SsHot,
        SsSelected,

        SsMaximum,
    };

    static RcPtr<Dui::CTheme> TmMakeDefaultTheme(bool bDark) noexcept;
    static RcPtr<Dui::CColorCollection> TmMakeDefaultColorCollection(bool bDark) noexcept;

    static const RcPtr<Dui::CTheme>& TmDefaultTheme(bool bDark) noexcept;
    static const RcPtr<Dui::CColorCollection>& TmDefaultColorCollection(bool bDark) noexcept;
private:
    struct ITEM
    {
        ComPtr<IDWriteTextLayout> pTlMain{};
        ComPtr<IDWriteTextLayout> pTlTranslation{};

        float x{};
        float y{};
        float cy{};
        float cx{};

        float cxMain{};
        float cxTranslation{};

        float yNoDelay{};            // 没有延迟的情况下歌词行的Y坐标

        eck::EasingCurve<eck::Easing::FOutExpo> ecBack{};
        float yAnDst{};
        float dAnCarry{};            // 打断时相对旧目标的位移
        float veAnCarry{};           // 打断时速度
        float kAnDamping{};          // 新动画的阻尼系数
        float msDelay{};             // 新动画的启动延迟
        BITBOOL bAnDelay : 1{};
        BITBOOL bSelected : 1{};     // 选中
        BITBOOL bCacheValid : 1{};   // 文本布局是否有效
        BITBOOL bAnBack : 1{};       // 正在运行项目热点背景动画
        BITBOOL bAnBackEnlarge : 1{};// 正在扩大，即鼠标已移入

        // 如果有必要调用KctWake则返回true

        bool OnSetHot() noexcept;
        bool OnKillHot() noexcept;
    };

    Dui::CScrollBar m_SB{};

    std::unique_ptr<CLyricRendererBase> m_pRenderer{};
    ComPtr<IDWriteTextFormat> m_pTfTranslation{};

    RefPtr<Lyric::CLyric> m_pLyric{};
    std::vector<ITEM> m_vItem{};
    int m_idxTop{ -1 };
    int m_idxHot{ -1 };
    int m_idxMark{ -1 };
    int m_idxCurr{ -1 };

    int m_idxPrevAnItem{ -1 },
        m_idxCurrAnItem{ -1 };
    float m_fAnValue{ 1.f };

    float m_msScrollExpand{};
    float m_kScrollExpand{};

    int m_tMouseIdle{};

    float m_fAutoScrollTarget{};
    float m_dItemDelayWave{};           // 新目标相对旧目标的位移
    float m_msAnDelay{};                // 错落动画定时
    float m_cyLinePadding{ 10.f };      // 项目间距
    float m_kMaxScale{ 1.1f };          // 高亮行的缩放比例
    float m_cxyItemMargin{ 14.f };      // 项目边距
    float m_dMainToTranslation{ 6.f };  // 歌词到翻译的行距

    int m_msLastInterval{};

    eck::Alignment m_eAlignH{ eck::Alignment::Near };// 水平对齐

    bool m_bAnItemBack{};            // 正在运行项目点燃背景动画
    bool m_bEnlarging{};             // 正在放大当前歌词行
    bool m_bScrollExpand{};          // 由于用户滚动操作，所有歌词行都正在放大或缩小
    bool m_bSeEnlarging{};           // ScrollExpand的操作是否为放大
    bool m_bAnItemDelay{};           // 当前正在运行错落动画

    // 忽略前景颜色，因为他们由IdCrText*指定
    Dui::SimpleStyle m_Style[SsMaximum]
    {
        { Dui::IdTmInvalid, Dui::IdTmInvalid, Dui::IdTmInvalid },
        { Dui::IdTmInvalid, Dui::IdCrBackHot, Dui::IdTmInvalid },
        { Dui::IdTmInvalid, Dui::IdCrBackPressed, Dui::IdTmInvalid },
    };


    void ItmReCalculateTop() noexcept;
    void ItmPaint(int idx) noexcept;
    int ItmIndexFromY(float y) const noexcept;
    void ItmLayout() noexcept;
    D2D1_RECT_F ItmGetRect(int idx) const noexcept
    {
        const auto& e = m_vItem[idx];
        return { e.x, e.y, e.x + e.cx, e.y + e.cy };
    }
    // 取当前项目中线所在Y坐标
    EckInlineNdCe float ItmGetCurrentItemTarget() const noexcept { return GetHeight() / 3.f; }

    void ItmInvalidate(int idx) noexcept;

    void ScrAnimationCallback(const Dui::IScrollController::SCC_CALLBACK_DATA& Data) noexcept;
    void ScrAutoScrolling() noexcept;
    void ScrScrollToItem(int idx) noexcept;
    void ScrManualScrolling() noexcept;
    void ScrDoItemScroll(float fPos) noexcept;
    void ScrFixItemPosition() noexcept;

    void MiBeginDetect() noexcept;
    EckInlineNdCe bool MiIsManualScroll() const noexcept { return m_tMouseIdle > 0; }
    void MiBeginScrollExpand(bool bEnlarge) noexcept;

    void ItmPrepareDelay(int idxCenter, float fPos) noexcept;
    void ItmCancelDelay() noexcept;
public:
    LRESULT OnEvent(UINT uMsg, WPARAM wParam, LPARAM lParam) noexcept override;

    // 调用方启动时钟周期性地检查当前时间对应的歌词行，每次检查后将结果传递到此方法
    HRESULT LrcSetCurrentLine(int idxCurr) noexcept;
    HRESULT LrcInitialize(RefPtr<Lyric::CLyric> pLyric) noexcept;
    void LrcClear() noexcept;

    void SetTextFormatTranslation(IDWriteTextFormat* pTf) noexcept;

    int ItmHitTest(Kw::Vector2 pt) noexcept;

    void TlTick(int iMs) noexcept override;
    bool TlIsValid() noexcept override { return m_bAnItemBack || m_bAnItemDelay; }
    int TlGetCurrentInterval() const noexcept override { return m_msLastInterval; }

    EckInlineNdCe bool IsEmpty() const noexcept { return m_vItem.empty(); }

    EckInlineNdCe auto& TmSimpleStyle(UINT ss) const noexcept { return m_Style[ss]; }
    EckInlineNdCe auto& TmSimpleStyle(UINT ss) noexcept { return m_Style[ss]; }
};