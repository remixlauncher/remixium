#pragma once

// The look of remixium: colors, cards, switches and the other pieces every tab is made of. It only needs ImGui, so
// tools can draw it without the game to see what it looks like.

#include "../../ImGui/imgui.h"
#include "../../ImGui/imgui_internal.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <unordered_map>
#include <vector>

namespace RemixUI
{
    // Colors: the ones of the logo, a violet that goes to pink where its sparkles are, on a night of the same violet
    inline const ImVec4 Background(0.039f, 0.031f, 0.075f, 1.f);
    inline const ImVec4 Sidebar(0.055f, 0.043f, 0.106f, 1.f);
    inline const ImVec4 Surface(0.075f, 0.059f, 0.141f, 1.f);
    inline const ImVec4 SurfaceHigh(0.106f, 0.086f, 0.192f, 1.f);
    inline const ImVec4 SurfaceHover(0.149f, 0.122f, 0.259f, 1.f);
    inline const ImVec4 Line(0.722f, 0.635f, 1.f, 0.10f);
    inline const ImVec4 Text(0.941f, 0.929f, 0.988f, 1.f);
    inline const ImVec4 Muted(0.647f, 0.612f, 0.784f, 1.f);
    inline const ImVec4 Faint(0.443f, 0.408f, 0.588f, 1.f);
    inline const ImVec4 Violet(0.502f, 0.322f, 1.f, 1.f);
    inline const ImVec4 VioletLight(0.690f, 0.580f, 1.f, 1.f);
    inline const ImVec4 VioletDark(0.365f, 0.192f, 0.835f, 1.f);
    inline const ImVec4 Pink(0.792f, 0.408f, 0.976f, 1.f);
    inline const ImVec4 Green(0.204f, 0.827f, 0.600f, 1.f);
    inline const ImVec4 Amber(0.984f, 0.749f, 0.141f, 1.f);
    inline const ImVec4 Red(0.973f, 0.443f, 0.443f, 1.f);
    inline const ImVec4 Blue(0.376f, 0.647f, 0.980f, 1.f);

    inline ImVec4 Alpha(ImVec4 Color, float A)
    {
        Color.w = A;
        return Color;
    }

    inline float UiScale = 1.f;
    inline float S(float Value) { return Value * UiScale; }

    // Animations: every value glides to where it should be, the same at any frame rate. A value seen for the first
    // time starts where it should be, so nothing moves when the window opens

    inline std::unordered_map<ImGuiID, float> Animations;

    inline float Approach(ImGuiID Id, float Target, float Speed = 14.f)
    {
        const auto [Entry, Added] = Animations.try_emplace(Id, Target);
        float& Value = Entry->second;
        if (!Added)
        {
            Value += (Target - Value) * (1.f - std::exp(-Speed * ImGui::GetIO().DeltaTime));
            if (std::fabs(Target - Value) < 0.002f)
                Value = Target;
        }
        return Value;
    }

    /** The same, for the item [Name] of the current ID stack */
    inline float Approach(const char* Name, float Target, float Speed = 14.f) { return Approach(ImGui::GetID(Name), Target, Speed); }

    inline float EaseOut(float T)
    {
        T = (std::max)(0.f, (std::min)(1.f, T));
        return 1.f - (1.f - T) * (1.f - T) * (1.f - T);
    }

    inline ImVec4 Mix(ImVec4 From, ImVec4 To, float T)
    {
        return ImVec4(From.x + (To.x - From.x) * T, From.y + (To.y - From.y) * T, From.z + (To.z - From.z) * T, From.w + (To.w - From.w) * T);
    }

    // Pages: the one opened comes in, rising a little, like the pages of the launcher

    inline int ShownPage = -1;
    inline double PageOpenedAt = -10.0;

    /** How far the page [Page] is in: 0 when it was just opened, 1 once it is in place */
    inline float PageProgress(int Page)
    {
        if (Page != ShownPage)
        {
            if (ShownPage != -1)
                PageOpenedAt = ImGui::GetTime();
            ShownPage = Page;
        }
        return EaseOut(static_cast<float>((ImGui::GetTime() - PageOpenedAt) / 0.24));
    }

    /** A rounded box filled from [From] on its left (its top when [Vertical]) to [To], like the logo */
    inline void GradientRect(ImDrawList* Draw, ImVec2 Min, ImVec2 Max, ImVec4 From, ImVec4 To, float Rounding, bool Vertical = false)
    {
        const int First = Draw->VtxBuffer.Size;
        Draw->AddRectFilled(Min, Max, IM_COL32_WHITE, Rounding);
        // KeepAlpha keeps the alpha of white: the colors bring their own
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(Draw, First, Draw->VtxBuffer.Size, Min, Vertical ? ImVec2(Min.x, Max.y) : ImVec2(Max.x, Min.y),
            ImGui::GetColorU32(ImVec4(From.x, From.y, From.z, 1.f)), ImGui::GetColorU32(ImVec4(To.x, To.y, To.z, 1.f)));
        if (From.w < 1.f || To.w < 1.f)
            for (int I = First; I < Draw->VtxBuffer.Size; ++I)
            {
                ImDrawVert& Vertex = Draw->VtxBuffer[I];
                const float T = Vertical ? (Vertex.pos.y - Min.y) / (std::max)(1.f, Max.y - Min.y) : (Vertex.pos.x - Min.x) / (std::max)(1.f, Max.x - Min.x);
                const float A = From.w + (To.w - From.w) * (std::max)(0.f, (std::min)(1.f, T));
                const ImU32 Alpha8 = static_cast<ImU32>(A * ((Vertex.col >> IM_COL32_A_SHIFT) & 0xFF));
                Vertex.col = (Vertex.col & ~IM_COL32_A_MASK) | (Alpha8 << IM_COL32_A_SHIFT);
            }
    }

    /** A soft round light, brightest at [Center] */
    inline void Glow(ImDrawList* Draw, ImVec2 Center, float Radius, ImVec4 Color)
    {
        // Many faint discs, so that no ring shows
        const int Steps = 40;
        for (int I = 0; I < Steps; ++I)
        {
            const float Ratio = 1.f - static_cast<float>(I) / Steps;
            Draw->AddCircleFilled(Center, Radius * Ratio, ImGui::GetColorU32(Alpha(Color, Color.w * 1.4f / Steps)), 64);
        }
    }

    /** The four-pointed sparkle of the logo */
    inline void Sparkle(ImDrawList* Draw, ImVec2 C, float Size, ImU32 Color)
    {
        const float Waist = Size * 0.22f;
        Draw->PathLineTo(ImVec2(C.x, C.y - Size));
        Draw->PathBezierQuadraticCurveTo(ImVec2(C.x + Waist * 0.35f, C.y - Waist * 0.35f), ImVec2(C.x + Size, C.y), 6);
        Draw->PathBezierQuadraticCurveTo(ImVec2(C.x + Waist * 0.35f, C.y + Waist * 0.35f), ImVec2(C.x, C.y + Size), 6);
        Draw->PathBezierQuadraticCurveTo(ImVec2(C.x - Waist * 0.35f, C.y + Waist * 0.35f), ImVec2(C.x - Size, C.y), 6);
        Draw->PathBezierQuadraticCurveTo(ImVec2(C.x - Waist * 0.35f, C.y - Waist * 0.35f), ImVec2(C.x, C.y - Size), 6);
        Draw->PathFillConcave(Color);
    }

    inline ImFont* RegularFont = nullptr;
    inline ImFont* StrongFont = nullptr;

    inline void PushStrong(float Size = 0.f) { ImGui::PushFont(StrongFont, Size); }
    inline void PushRegular(float Size) { ImGui::PushFont(RegularFont, Size); }

    /** Segoe UI when Windows has it, otherwise the font of the DLL */
    inline void LoadFonts(ImGuiIO& IO, void* Fallback, int FallbackSize)
    {
        const float Size = 15.f;
        ImFontConfig Config;
        Config.FontDataOwnedByAtlas = false;
        const auto Exists = [](const char* Path)
        {
            FILE* File = nullptr;
            if (fopen_s(&File, Path, "rb") != 0 || !File)
                return false;
            fclose(File);
            return true;
        };

        RegularFont = Exists("C:\\Windows\\Fonts\\segoeui.ttf")
            ? IO.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", Size)
            : IO.Fonts->AddFontFromMemoryTTF(Fallback, FallbackSize, Size, &Config);
        StrongFont = Exists("C:\\Windows\\Fonts\\seguisb.ttf")
            ? IO.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisb.ttf", Size) : RegularFont;
    }

    inline void ApplyTheme(ImGuiStyle& Style)
    {
        Style.WindowRounding = 0.f;
        Style.WindowBorderSize = 0.f;
        Style.ChildBorderSize = 0.f;
        Style.PopupRounding = 10.f;
        Style.PopupBorderSize = 1.f;
        Style.WindowPadding = ImVec2(12.f, 12.f);
        Style.FramePadding = ImVec2(10.f, 7.f);
        Style.FrameRounding = 7.f;
        Style.FrameBorderSize = 1.f;
        Style.ItemSpacing = ImVec2(12.f, 8.f);
        Style.ItemInnerSpacing = ImVec2(8.f, 4.f);
        Style.GrabMinSize = 12.f;
        Style.GrabRounding = 5.f;
        Style.ScrollbarSize = 10.f;
        Style.ScrollbarRounding = 5.f;
        Style.TabRounding = 6.f;
        Style.SeparatorTextBorderSize = 1.f;
        Style.DisabledAlpha = 0.45f;

        ImVec4* Colors = Style.Colors;
        Colors[ImGuiCol_WindowBg] = Background;
        Colors[ImGuiCol_ChildBg] = ImVec4(0.f, 0.f, 0.f, 0.f);
        Colors[ImGuiCol_PopupBg] = SurfaceHigh;
        Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.f, 0.f, 0.f, 0.60f);
        Colors[ImGuiCol_Border] = Line;
        Colors[ImGuiCol_BorderShadow] = ImVec4(0.f, 0.f, 0.f, 0.f);
        Colors[ImGuiCol_Text] = Text;
        Colors[ImGuiCol_TextDisabled] = Faint;
        Colors[ImGuiCol_TextSelectedBg] = Alpha(Violet, 0.35f);
        Colors[ImGuiCol_FrameBg] = SurfaceHigh;
        Colors[ImGuiCol_FrameBgHovered] = SurfaceHover;
        Colors[ImGuiCol_FrameBgActive] = SurfaceHover;
        Colors[ImGuiCol_TitleBg] = Sidebar;
        Colors[ImGuiCol_TitleBgActive] = Sidebar;
        Colors[ImGuiCol_TitleBgCollapsed] = Sidebar;
        Colors[ImGuiCol_MenuBarBg] = Sidebar;
        Colors[ImGuiCol_CheckMark] = VioletLight;
        Colors[ImGuiCol_SliderGrab] = Violet;
        Colors[ImGuiCol_SliderGrabActive] = VioletLight;
        Colors[ImGuiCol_Button] = SurfaceHigh;
        Colors[ImGuiCol_ButtonHovered] = SurfaceHover;
        Colors[ImGuiCol_ButtonActive] = Alpha(Violet, 0.35f);
        Colors[ImGuiCol_Header] = Alpha(Violet, 0.16f);
        Colors[ImGuiCol_HeaderHovered] = Alpha(Violet, 0.24f);
        Colors[ImGuiCol_HeaderActive] = Alpha(Violet, 0.32f);
        Colors[ImGuiCol_Separator] = Line;
        Colors[ImGuiCol_SeparatorHovered] = Alpha(Violet, 0.5f);
        Colors[ImGuiCol_SeparatorActive] = Violet;
        Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.f, 0.f, 0.f, 0.f);
        Colors[ImGuiCol_ScrollbarGrab] = ImVec4(1.f, 1.f, 1.f, 0.10f);
        Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1.f, 1.f, 1.f, 0.18f);
        Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(1.f, 1.f, 1.f, 0.26f);
        Colors[ImGuiCol_Tab] = Surface;
        Colors[ImGuiCol_TabHovered] = Alpha(Violet, 0.24f);
        Colors[ImGuiCol_TabSelected] = Alpha(Violet, 0.32f);
        Colors[ImGuiCol_PlotLines] = Violet;
        Colors[ImGuiCol_PlotHistogram] = Violet;
        Colors[ImGuiCol_NavCursor] = Alpha(Violet, 0.8f);
    }

    // Cards: a section is a card, drawn before what it holds with the height it had on the frame before

    inline std::unordered_map<ImGuiID, float> CardHeights;
    inline ImGuiID CurrentCard = 0;
    inline ImVec2 CurrentCardPos(0.f, 0.f);
    inline float CurrentCardWidth = 0.f;
    inline float CurrentCardTitleY = 0.f;
    inline float CardRight = 0.f;

    inline float CardPadding() { return S(16.f); }

    /** The width of what fills half a card of [Width] */
    inline float HalfOfCard(float Width)
    {
        return (std::floor)((Width - CardPadding() * 2.f - S(12.f)) * 0.5f);
    }

    /** The cards that are open: a card shows only its title until it is clicked (the window stays small) */
    inline std::unordered_map<ImGuiID, bool> CardOpen;
    /** The card whose body is hidden now: BeginSectionBody puts it in a child of no height, EndSectionBody closes it */
    inline bool CurrentCardHidden = false;

    inline void SectionHeader(const char* Title, float Width)
    {
        const ImVec2 Pos = ImGui::GetCursorScreenPos();
        const ImGuiID Id = ImGui::GetID(Title);
        bool& Open = CardOpen[Id];
        // The title row: a click opens or closes the card
        {
            const ImVec2 Back = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(Pos);
            ImGui::PushID(Title);
            // A button of the title row (CardAction) still takes its own clicks
            ImGui::SetNextItemAllowOverlap();
            if (ImGui::InvisibleButton("##card", ImVec2(Width, S(13.f) + ImGui::GetTextLineHeight() + S(11.f))))
                Open = !Open;
            ImGui::PopID();
            ImGui::SetCursorScreenPos(Back);
        }
        CurrentCardHidden = !Open;
        auto* Draw = ImGui::GetWindowDrawList();
        const auto Known = CardHeights.find(Id);
        if (Known != CardHeights.end())
        {
            const ImVec2 End(Pos.x + Width, Pos.y + Known->second);
            // Its edge lights up a little under the mouse
            const bool Hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseHoveringRect(Pos, End);
            const float Light = Approach(Id + 1, Hovered ? 1.f : 0.f, 10.f);
            Draw->AddRectFilled(Pos, End, ImGui::GetColorU32(Mix(Surface, ImVec4(0.086f, 0.067f, 0.161f, 1.f), Light)), S(12.f));
            Draw->AddRect(Pos, End, ImGui::GetColorU32(Mix(Line, Alpha(VioletLight, 0.20f), Light)), S(12.f));
        }

        CurrentCard = Id;
        CurrentCardPos = Pos;
        CurrentCardWidth = Width;
        CardRight = Pos.x + Width - CardPadding();
        CurrentCardTitleY = Pos.y + S(13.f);

        // A short stroke of the colors of the logo before the title
        const float LineH = ImGui::GetTextLineHeight();
        GradientRect(Draw, ImVec2(Pos.x + CardPadding(), CurrentCardTitleY + LineH * 0.18f),
            ImVec2(Pos.x + CardPadding() + S(3.f), CurrentCardTitleY + LineH * 0.86f), Pink, Violet, S(1.5f), true);
        ImGui::SetCursorScreenPos(ImVec2(Pos.x + CardPadding() + S(10.f), CurrentCardTitleY));
        PushStrong(15.f);
        ImGui::PushStyleColor(ImGuiCol_Text, Text);
        ImGui::TextUnformatted(Title);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        // Open or closed, on the right of the title
        {
            const char* Mark = Open ? "-" : "+";
            const ImVec2 MarkSize = ImGui::CalcTextSize(Mark);
            Draw->AddText(ImVec2(Pos.x + Width - CardPadding() - MarkSize.x, CurrentCardTitleY), ImGui::GetColorU32(Muted), Mark);
            if (!Open)
                CardRight = Pos.x + Width - CardPadding() - MarkSize.x - S(10.f);
        }
        ImGui::SetCursorScreenPos(ImVec2(Pos.x, CurrentCardTitleY + ImGui::GetTextLineHeight() + (Open ? S(11.f) : S(2.f))));
    }

    /** A small button on the right of the title of the card: call it right after SectionHeader */
    inline bool CardAction(const char* Label)
    {
        const ImVec2 Back = ImGui::GetCursorScreenPos();
        const ImVec2 Size = ImGui::CalcTextSize(Label, nullptr, true);
        const float Width = Size.x + S(18.f);
        const float Height = S(24.f);
        ImGui::SetCursorScreenPos(ImVec2(CardRight - Width, CurrentCardTitleY - S(3.f)));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(9.f), S(2.f)));
        ImGui::PushStyleColor(ImGuiCol_Text, Muted);
        const bool Pressed = ImGui::Button(Label, ImVec2(Width, Height));
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::SetCursorScreenPos(Back);
        return Pressed;
    }

    inline void BeginSectionBody()
    {
        // A closed card: its body is drawn in a child of no height, out of sight and out of reach of the mouse
        if (CurrentCardHidden)
            ImGui::BeginChild(ImGui::GetID("##hidden-body"), ImVec2(CurrentCardWidth, 1.f), false,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoBackground);
        ImGui::Indent(CardPadding());
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(12.f), S(8.f)));
    }

    inline void EndSectionBody()
    {
        const float Spacing = ImGui::GetStyle().ItemSpacing.y;
        ImGui::PopStyleVar();
        ImGui::Unindent(CardPadding());
        if (CurrentCardHidden)
        {
            // The body may end on a cursor move: an item, so that ImGui closes the child without complaint
            ImGui::Dummy(ImVec2(0.f, 0.f));
            ImGui::EndChild();
            CurrentCardHidden = false;
            // Only the title: the card ends under it
            const float Bottom = CurrentCardTitleY + ImGui::GetTextLineHeight() + S(13.f);
            if (CurrentCard)
                CardHeights[CurrentCard] = Bottom - CurrentCardPos.y;
            CurrentCard = 0;
            CardRight = 0.f;
            ImGui::SetCursorScreenPos(ImVec2(CurrentCardPos.x, Bottom));
            ImGui::Dummy(ImVec2(0.f, (std::max)(0.f, S(8.f) - ImGui::GetStyle().ItemSpacing.y)));
            return;
        }

        const float Bottom = ImGui::GetCursorScreenPos().y - Spacing + S(15.f);
        if (CurrentCard)
            CardHeights[CurrentCard] = Bottom - CurrentCardPos.y;
        CurrentCard = 0;
        CardRight = 0.f;
        // An item, so that ImGui knows the window goes this far and can scroll to it: it moves on by the spacing
        ImGui::SetCursorScreenPos(ImVec2(CurrentCardPos.x, Bottom));
        ImGui::Dummy(ImVec2(0.f, (std::max)(0.f, S(12.f) - ImGui::GetStyle().ItemSpacing.y)));
    }

    // Flow: buttons, switches and sliders of the same kind share a row as long as they fit

    enum class EFlow { None, Button, Toggle, Option, Slider };

    inline EFlow FlowKind = EFlow::None;
    inline ImVec2 FlowLastMax(0.f, 0.f);
    inline ImGuiID FlowWindow = 0;
    inline float FlowIndent = 0.f;
    inline float FieldWidth = 260.f;

    inline void FlowPlace(EFlow Kind, float Width)
    {
        ImGuiWindow* Window = ImGui::GetCurrentWindow();
        const ImVec2 LastMax = ImGui::GetItemRectMax();
        if (FlowKind == Kind && FlowWindow == Window->ID && FlowIndent == Window->DC.Indent.x &&
            LastMax.x == FlowLastMax.x && LastMax.y == FlowLastMax.y && CardRight > 0.f &&
            LastMax.x + S(12.f) + Width <= CardRight + 1.f)
        {
            ImGui::SameLine(0.f, S(12.f));
            // Level with the top of the row, whatever is in it
            Window->DC.CurrLineTextBaseOffset = 0.f;
        }
    }

    inline void FlowDone(EFlow Kind)
    {
        ImGuiWindow* Window = ImGui::GetCurrentWindow();
        FlowKind = Kind;
        FlowWindow = Window->ID;
        FlowIndent = Window->DC.Indent.x;
        FlowLastMax = ImGui::GetItemRectMax();
    }

    inline bool FlowButton(const char* Label, float Width)
    {
        FlowPlace(EFlow::Button, Width);
        const bool Pressed = ImGui::Button(Label, ImVec2(Width, 0.f));
        FlowDone(EFlow::Button);
        return Pressed;
    }

    /** Asks before it does what it cannot undo: true once the player confirmed */
    inline bool ConfirmButton(const char* Label, float Width, const char* Question)
    {
        FlowPlace(EFlow::Button, Width);
        ImGui::PushID(Label);
        ImGui::PushStyleColor(ImGuiCol_Text, Red);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Alpha(Red, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, Alpha(Red, 0.28f));
        if (ImGui::Button(Label, ImVec2(Width, 0.f)))
            ImGui::OpenPopup("##confirm");
        ImGui::PopStyleColor(3);
        FlowDone(EFlow::Button);
        const ImVec2 LastMax = FlowLastMax;

        bool Confirmed = false;
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(S(380.f), 0.f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(20.f), S(18.f)));
        if (ImGui::BeginPopupModal("##confirm", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
        {
            PushStrong(17.f);
            ImGui::TextUnformatted(Label);
            ImGui::PopFont();
            ImGui::Dummy(ImVec2(0.f, S(2.f)));
            ImGui::PushStyleColor(ImGuiCol_Text, Muted);
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(Question);
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
            ImGui::Dummy(ImVec2(0.f, S(8.f)));

            const float ButtonWidth = (ImGui::GetContentRegionAvail().x - S(10.f)) * 0.5f;
            if (ImGui::Button("Cancel", ImVec2(ButtonWidth, 0.f)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
                ImGui::CloseCurrentPopup();
            ImGui::SameLine(0.f, S(10.f));
            ImGui::PushStyleColor(ImGuiCol_Button, Alpha(Red, 0.85f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Red);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, Alpha(Red, 0.7f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.03f, 0.03f, 1.f));
            if (ImGui::Button("Confirm", ImVec2(ButtonWidth, 0.f)))
            {
                Confirmed = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::PopStyleColor(4);
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        ImGui::PopID();
        FlowLastMax = LastMax;
        return Confirmed;
    }

    inline std::unordered_map<ImGuiID, float> ToggleKnobs;

    /** A switch in place of a checkbox */
    inline bool Toggle(const char* Label, bool* Value)
    {
        const float Width = FieldWidth;
        const float Height = S(26.f);
        FlowPlace(EFlow::Toggle, Width);
        const ImVec2 Pos = ImGui::GetCursorScreenPos();
        const bool Pressed = ImGui::InvisibleButton(Label, ImVec2(Width, Height));
        const ImGuiID Id = ImGui::GetItemID();
        const bool Hovered = ImGui::IsItemHovered();
        if (Pressed)
            *Value = !*Value;

        float& Knob = ToggleKnobs.try_emplace(Id, *Value ? 1.f : 0.f).first->second;
        const float Step = (std::min)(1.f, ImGui::GetIO().DeltaTime * 14.f);
        Knob += ((*Value ? 1.f : 0.f) - Knob) * Step;

        auto* Draw = ImGui::GetWindowDrawList();
        const float TrackW = S(32.f);
        const float TrackH = S(18.f);
        const ImVec2 TrackPos(Pos.x, Pos.y + (Height - TrackH) * 0.5f);
        const ImVec4 Off = Mix(SurfaceHigh, SurfaceHover, Approach(Id + 1, Hovered ? 1.f : 0.f, 16.f));
        const ImVec2 TrackEnd(TrackPos.x + TrackW, TrackPos.y + TrackH);
        Draw->AddRectFilled(TrackPos, TrackEnd, ImGui::GetColorU32(Off), TrackH * 0.5f);
        if (Knob > 0.01f)
            GradientRect(Draw, TrackPos, TrackEnd, Alpha(Violet, Knob), Alpha(Pink, Knob), TrackH * 0.5f);
        if (Knob < 0.99f)
            Draw->AddRect(TrackPos, ImVec2(TrackPos.x + TrackW, TrackPos.y + TrackH), ImGui::GetColorU32(Line), TrackH * 0.5f);
        const float Radius = TrackH * 0.5f - S(3.f);
        const float Travel = TrackW - (Radius + S(3.f)) * 2.f;
        Draw->AddCircleFilled(ImVec2(TrackPos.x + Radius + S(3.f) + Travel * Knob, TrackPos.y + TrackH * 0.5f), Radius,
            ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.55f + 0.45f * Knob)), 20);

        const char* TextEnd = ImGui::FindRenderedTextEnd(Label);
        const float TextY = Pos.y + (Height - ImGui::GetTextLineHeight()) * 0.5f;
        const ImVec2 TextPos(TrackPos.x + TrackW + S(10.f), TextY);
        ImGui::PushStyleColor(ImGuiCol_Text, Mix(Muted, Text, (std::max)(Knob, Approach(Id + 2, Hovered ? 1.f : 0.f, 16.f))));
        ImGui::RenderTextClipped(TextPos, ImVec2(Pos.x + Width, Pos.y + Height), Label, TextEnd, nullptr);
        ImGui::PopStyleColor();
        if (Hovered && ImGui::CalcTextSize(Label, TextEnd).x > Width - TrackW - S(10.f))
            ImGui::SetTooltip("%.*s", static_cast<int>(TextEnd - Label), Label);

        FlowDone(EFlow::Toggle);
        return Pressed;
    }

    // Options: the rows of the playlists, which the search box above them narrows

    inline char OptionFilter[64] = {};

    /** Whether [Text] has [Part], whatever the case */
    inline bool ContainsText(const char* Text, const char* End, const char* Part)
    {
        const auto Lower = [](char C) { return static_cast<char>(std::tolower(static_cast<unsigned char>(C))); };
        const size_t Needle = strlen(Part);
        for (const char* Start = Text; Start + Needle <= End; ++Start)
        {
            size_t At = 0;
            while (At < Needle && Lower(Start[At]) == Lower(Part[At]))
                ++At;
            if (At == Needle)
                return true;
        }
        return false;
    }

    inline bool OptionMatches(const char* Label)
    {
        return !OptionFilter[0] || ContainsText(Label, ImGui::FindRenderedTextEnd(Label), OptionFilter);
    }

    inline bool Option(const char* Label, int* Value, int Choice)
    {
        if (!OptionMatches(Label))
            return false;

        const float Width = FieldWidth;
        const float Height = S(36.f);
        FlowPlace(EFlow::Option, Width);
        const ImVec2 Pos = ImGui::GetCursorScreenPos();
        const bool Pressed = ImGui::InvisibleButton(Label, ImVec2(Width, Height));
        const bool Hovered = ImGui::IsItemHovered();
        if (Pressed)
            *Value = Choice;
        const bool Selected = *Value == Choice;
        const ImGuiID Id = ImGui::GetItemID();
        const float Hover = Approach(Id + 1, Hovered ? 1.f : 0.f, 16.f);
        const float Pick = Approach(Id + 2, Selected ? 1.f : 0.f, 12.f);
        // Pressed, it gives a little
        const float Press = Approach(Id + 3, ImGui::IsItemActive() ? 1.f : 0.f, 24.f);

        auto* Draw = ImGui::GetWindowDrawList();
        const float Shrink = Press * S(1.5f);
        const ImVec2 Min(Pos.x + Shrink, Pos.y + Shrink);
        const ImVec2 End(Pos.x + Width - Shrink, Pos.y + Height - Shrink);
        Draw->AddRectFilled(Min, End, ImGui::GetColorU32(Mix(Mix(SurfaceHigh, SurfaceHover, Hover), Alpha(Violet, 0.16f), Pick)), S(8.f));
        if (Pick > 0.01f)
            // The pink of the sparkles on the left, fading out
            GradientRect(Draw, ImVec2(Min.x + 1.f, Min.y + 1.f), ImVec2(End.x - 1.f, End.y - 1.f), Alpha(Pink, 0.16f * Pick), Alpha(Violet, 0.f), S(8.f));
        Draw->AddRect(Min, End, ImGui::GetColorU32(Mix(Line, Alpha(Violet, 0.75f), Pick)), S(8.f));

        // The ring turns into the sparkle of the logo
        const ImVec2 Dot(Pos.x + S(18.f), Pos.y + Height * 0.5f);
        if (Pick < 0.99f)
            Draw->AddCircle(Dot, S(6.f) * (1.f - Pick * 0.5f), ImGui::GetColorU32(Alpha(Mix(Faint, Muted, Hover), 1.f - Pick)), 24, S(1.5f));
        if (Pick > 0.01f)
            Sparkle(Draw, Dot, S(6.5f) * EaseOut(Pick), ImGui::GetColorU32(Alpha(VioletLight, Pick)));

        const char* TextEnd = ImGui::FindRenderedTextEnd(Label);
        ImGui::PushStyleColor(ImGuiCol_Text, Mix(Muted, Text, (std::max)(Hover, Pick)));
        ImGui::RenderTextClipped(ImVec2(Pos.x + S(34.f), Pos.y), ImVec2(End.x - S(8.f), End.y), Label, TextEnd, nullptr, ImVec2(0.f, 0.5f));
        ImGui::PopStyleColor();
        if (Hovered && ImGui::CalcTextSize(Label, TextEnd).x > Width - S(42.f))
            ImGui::SetTooltip("%.*s", static_cast<int>(TextEnd - Label), Label);

        FlowDone(EFlow::Option);
        return Pressed;
    }

    /** A slider with its name above it */
    template <typename FDrawSlider>
    inline bool LabeledField(const char* Label, float Width, FDrawSlider&& DrawSlider)
    {
        FlowPlace(EFlow::Slider, Width);
        ImGui::BeginGroup();
        ImGui::PushStyleColor(ImGuiCol_Text, Muted);
        ImGui::TextUnformatted(Label);
        ImGui::PopStyleColor();
        ImGui::SetNextItemWidth(Width);
        const bool Changed = DrawSlider();
        ImGui::EndGroup();
        FlowDone(EFlow::Slider);
        return Changed;
    }

    // Icons of the sidebar, drawn so that they stay sharp at every scale

    enum class EIcon { Match, Lategame, Playlist, Creative, Map, Bot, Players, Calendar, Trickshot, Credits };

    inline void DrawIcon(ImDrawList* Draw, EIcon Icon, ImVec2 C, ImU32 Color)
    {
        const float U = S(1.f);
        const float T = S(1.5f);
        const auto P = [&](float X, float Y) { return ImVec2(C.x + X * U, C.y + Y * U); };
        const auto Seg = [&](float X1, float Y1, float X2, float Y2) { Draw->AddLine(P(X1, Y1), P(X2, Y2), Color, T); };
        const auto Box = [&](float X1, float Y1, float X2, float Y2, float R) { Draw->AddRect(P(X1, Y1), P(X2, Y2), Color, R * U, 0, T); };

        switch (Icon)
        {
        case EIcon::Match: // A pulse
        {
            const ImVec2 Points[] = { P(-8, 0), P(-4, 0), P(-2, -6), P(2, 6), P(4, 0), P(8, 0) };
            Draw->AddPolyline(Points, 6, Color, 0, T);
            break;
        }
        case EIcon::Lategame: // The zone, closing
            Draw->AddCircle(C, 7.5f * U, Color, 28, T);
            Draw->AddCircleFilled(C, 2.5f * U, Color, 16);
            break;
        case EIcon::Playlist: // A list
            for (float Y : { -5.f, 0.f, 5.f })
            {
                Draw->AddCircleFilled(P(-7, Y), 1.3f * U, Color, 10);
                Seg(-3, Y, 8, Y);
            }
            break;
        case EIcon::Creative: // A block
        {
            const ImVec2 Points[] = { P(0, -8), P(7, -4), P(7, 4), P(0, 8), P(-7, 4), P(-7, -4) };
            Draw->AddPolyline(Points, 6, Color, ImDrawFlags_Closed, T);
            Seg(-7, -4, 0, 0);
            Seg(7, -4, 0, 0);
            Seg(0, 0, 0, 8);
            break;
        }
        case EIcon::Map: // A folded map
        {
            const ImVec2 Points[] = { P(-8, -5), P(-3, -7), P(3, -5), P(8, -7), P(8, 5), P(3, 7), P(-3, 5), P(-8, 7) };
            Draw->AddPolyline(Points, 8, Color, ImDrawFlags_Closed, T);
            Seg(-3, -7, -3, 5);
            Seg(3, -5, 3, 7);
            break;
        }
        case EIcon::Bot: // A head with two eyes
            Box(-7, -4, 7, 7, 3);
            Seg(0, -4, 0, -7);
            Draw->AddCircleFilled(P(-3, 1), 1.4f * U, Color, 10);
            Draw->AddCircleFilled(P(3, 1), 1.4f * U, Color, 10);
            break;
        case EIcon::Players: // Somebody
            Draw->AddCircle(P(0, -3.5f), 3.5f * U, Color, 18, T);
            Draw->PathArcTo(P(0, 8), 7.f * U, IM_PI, IM_PI * 2.f, 18);
            Draw->PathStroke(Color, 0, T);
            break;
        case EIcon::Calendar:
            Box(-7, -6, 7, 7, 2);
            Seg(-7, -2, 7, -2);
            Seg(-3, -8, -3, -5);
            Seg(3, -8, 3, -5);
            break;
        case EIcon::Trickshot: // A crosshair
            Draw->AddCircle(C, 5.5f * U, Color, 24, T);
            Seg(0, -8, 0, -3);
            Seg(0, 3, 0, 8);
            Seg(-8, 0, -3, 0);
            Seg(3, 0, 8, 0);
            break;
        case EIcon::Credits: // A star
        {
            ImVec2 Points[10];
            for (int I = 0; I < 10; ++I)
            {
                const float Angle = -IM_PI * 0.5f + I * IM_PI / 5.f;
                const float Radius = (I % 2 == 0 ? 8.f : 3.6f) * U;
                Points[I] = ImVec2(C.x + std::cos(Angle) * Radius, C.y + std::sin(Angle) * Radius);
            }
            Draw->AddPolyline(Points, 10, Color, ImDrawFlags_Closed, T);
            break;
        }
        }
    }

    inline void SidebarGroup(const char* Title, float Y)
    {
        ImGui::SetCursorPos(ImVec2(S(22.f), Y));
        PushStrong(11.f);
        ImGui::PushStyleColor(ImGuiCol_Text, Faint);
        ImGui::TextUnformatted(Title);
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }

    // The highlight of the open tab glides from one tab to the other: the tab that is open says where it should be,
    // the first tab of the next frame draws it, under all of them

    inline float SidebarPillY = -1.f;
    inline float SidebarPillTarget = -1.f;
    inline float SidebarPillHeight = 0.f;
    inline int SidebarPillFrame = -1;

    /** One tab: the rows of the sidebar. [Badge] is a number on its right, none when it is 0 */
    inline void SidebarItem(const char* Label, EIcon Icon, int Value, float Y, float Height, int* Active, int Badge = 0)
    {
        auto* Draw = ImGui::GetWindowDrawList();
        const float Inset = S(10.f);
        const float RowW = ImGui::GetWindowWidth() - Inset * 2.f;
        if (SidebarPillFrame != ImGui::GetFrameCount())
        {
            SidebarPillFrame = ImGui::GetFrameCount();
            if (SidebarPillTarget >= 0.f)
            {
                if (SidebarPillY < 0.f)
                    SidebarPillY = SidebarPillTarget;
                SidebarPillY += (SidebarPillTarget - SidebarPillY) * (1.f - std::exp(-18.f * ImGui::GetIO().DeltaTime));
                if (std::fabs(SidebarPillTarget - SidebarPillY) < 0.25f)
                    SidebarPillY = SidebarPillTarget;
                const ImVec2 WindowPos = ImGui::GetWindowPos();
                const ImVec2 Min(WindowPos.x + Inset, WindowPos.y + SidebarPillY - ImGui::GetScrollY());
                const ImVec2 Max(Min.x + RowW, Min.y + SidebarPillHeight);
                GradientRect(Draw, Min, Max, Alpha(Violet, 0.26f), Alpha(Violet, 0.06f), S(8.f));
                // A bar of the colors of the logo on its left
                GradientRect(Draw, ImVec2(Min.x, Min.y + S(9.f)), ImVec2(Min.x + S(3.f), Max.y - S(9.f)), Pink, Violet, S(1.5f), true);
            }
            SidebarPillTarget = -1.f;
        }

        ImGui::PushID(Value);
        const bool IsActive = *Active == Value;
        if (IsActive)
        {
            SidebarPillTarget = Y;
            SidebarPillHeight = Height;
        }
        ImGui::SetCursorPos(ImVec2(Inset, Y));
        const ImVec2 Pos = ImGui::GetCursorScreenPos();
        const ImVec2 Size(RowW, Height);
        if (ImGui::InvisibleButton("##tab", Size))
            *Active = Value;
        const bool Hovered = ImGui::IsItemHovered();
        if (Hovered)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        const ImGuiID Id = ImGui::GetItemID();
        const float Hover = Approach(Id + 1, Hovered && !IsActive ? 1.f : 0.f, 16.f);
        const float On = Approach(Id + 2, IsActive ? 1.f : 0.f, 14.f);

        const ImVec2 End(Pos.x + Size.x, Pos.y + Size.y);
        if (Hover > 0.01f)
            Draw->AddRectFilled(Pos, End, ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.045f * Hover)), S(8.f));

        const ImVec4 Color = Mix(Muted, Text, (std::max)(Hover, On));
        // The icon nudges right as the tab opens
        DrawIcon(Draw, Icon, ImVec2(Pos.x + S(20.f) + On * S(2.f), Pos.y + Height * 0.5f), ImGui::GetColorU32(Mix(Color, VioletLight, On)));
        const ImVec2 TextSize = ImGui::CalcTextSize(Label);
        Draw->AddText(ImVec2(Pos.x + S(38.f) + On * S(2.f), Pos.y + (Height - TextSize.y) * 0.5f), ImGui::GetColorU32(Color), Label);

        if (Badge > 0)
        {
            char Number[16];
            snprintf(Number, sizeof(Number), "%d", Badge);
            const ImVec2 NumberSize = ImGui::CalcTextSize(Number);
            const float BadgeW = (std::max)(S(20.f), NumberSize.x + S(10.f));
            const ImVec2 BadgePos(End.x - BadgeW - S(8.f), Pos.y + (Height - S(18.f)) * 0.5f);
            GradientRect(Draw, BadgePos, ImVec2(BadgePos.x + BadgeW, BadgePos.y + S(18.f)), Alpha(Violet, 0.55f), Alpha(Pink, 0.55f), S(9.f));
            Draw->AddText(ImVec2(BadgePos.x + (BadgeW - NumberSize.x) * 0.5f, BadgePos.y + (S(18.f) - NumberSize.y) * 0.5f), ImGui::GetColorU32(Text), Number);
        }
        ImGui::PopID();
    }

    /** The main button of the sidebar. [Progress] above 0 fills it from the left: the countdown of Auto Host */
    inline bool PrimaryButton(const char* Id_, const char* Label, ImVec2 Size, bool Enabled, float Progress = 0.f)
    {
        const ImVec2 Pos = ImGui::GetCursorScreenPos();
        bool Pressed = false;
        if (Enabled)
            Pressed = ImGui::InvisibleButton(Id_, Size);
        else
            ImGui::Dummy(Size);
        const bool Hovered = Enabled && ImGui::IsItemHovered();
        const bool Held = Enabled && ImGui::IsItemActive();
        if (Hovered)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

        auto* Draw = ImGui::GetWindowDrawList();
        const ImGuiID Id = ImGui::GetID(Id_);
        const float Hover = Approach(Id + 1, Hovered ? 1.f : 0.f, 14.f);
        const float Press = Approach(Id + 2, Held ? 1.f : 0.f, 26.f);
        const float On = Approach(Id + 3, Enabled ? 1.f : 0.f, 10.f);
        const float Filled = Approach(Id + 4, (std::min)(Progress, 1.f), 8.f);
        // Pressed, it sinks a little
        const float Shrink = Press * S(2.f);
        const ImVec2 Min(Pos.x + Shrink, Pos.y + Shrink);
        const ImVec2 End(Pos.x + Size.x - Shrink, Pos.y + Size.y - Shrink);
        const float Radius = S(8.f);
        const float Time = static_cast<float>(ImGui::GetTime());
        Draw->AddRectFilled(Min, End, ImGui::GetColorU32(SurfaceHigh), Radius);
        if (Filled > 0.002f && On < 0.99f)
            GradientRect(Draw, Min, ImVec2(Min.x + (End.x - Min.x) * Filled, End.y), Alpha(VioletDark, 0.7f), Alpha(Pink, 0.7f), Radius);
        if (On > 0.01f)
        {
            // The violet of the logo going to the pink of its sparkles, a little lighter under the mouse
            const float Light = Hover * 0.08f - Press * 0.10f;
            const auto Shade = [&](ImVec4 Color) { return ImVec4((std::min)(1.f, Color.x + Light), (std::min)(1.f, Color.y + Light), (std::min)(1.f, Color.z + Light), On); };
            Glow(Draw, ImVec2(Pos.x + Size.x * 0.5f, Pos.y + Size.y * 0.5f), Size.x * (0.52f + 0.06f * Hover), Alpha(Violet, (0.16f + 0.16f * Hover) * On));
            GradientRect(Draw, Min, End, Shade(VioletDark), Shade(Pink), Radius);
            // The light on its top edge, and a shine that sweeps across under the mouse
            GradientRect(Draw, ImVec2(Min.x + 1.f, Min.y + 1.f), ImVec2(End.x - 1.f, Min.y + Size.y * 0.5f), ImVec4(1.f, 1.f, 1.f, 0.14f * On), ImVec4(1.f, 1.f, 1.f, 0.f), Radius, true);
            if (Hover > 0.01f)
            {
                const float Sweep = std::fmod(Time * 0.55f, 1.f) * 1.6f - 0.3f;
                const float ShineX = Min.x + (End.x - Min.x) * Sweep;
                Draw->PushClipRect(Min, End, true);
                GradientRect(Draw, ImVec2(ShineX - S(40.f), Min.y), ImVec2(ShineX, End.y), ImVec4(1.f, 1.f, 1.f, 0.f), ImVec4(1.f, 1.f, 1.f, 0.12f * Hover * On), 0.f);
                GradientRect(Draw, ImVec2(ShineX, Min.y), ImVec2(ShineX + S(40.f), End.y), ImVec4(1.f, 1.f, 1.f, 0.12f * Hover * On), ImVec4(1.f, 1.f, 1.f, 0.f), 0.f);
                Draw->PopClipRect();
            }
            // Its sparkles twinkle
            const float Twinkle = 0.5f + 0.5f * std::sin(Time * 2.6f);
            Sparkle(Draw, ImVec2(End.x - S(16.f), Min.y + S(12.f)), S(5.f) * (0.82f + 0.18f * Twinkle), ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.9f * On)));
            Sparkle(Draw, ImVec2(End.x - S(27.f), Min.y + S(22.f)), S(2.5f) * (1.f - 0.25f * Twinkle), ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.6f * On)));
        }
        if (On < 0.99f)
            Draw->AddRect(Min, End, ImGui::GetColorU32(Alpha(Line, Line.w * (1.f - On))), Radius);

        PushStrong(14.f);
        const ImVec2 TextSize = ImGui::CalcTextSize(Label);
        Draw->AddText(ImVec2(Pos.x + (Size.x - TextSize.x) * 0.5f, Pos.y + (Size.y - TextSize.y) * 0.5f),
            ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, Enabled ? 1.f : 0.85f)), Label);
        ImGui::PopFont();
        return Pressed;
    }

    /** The bar at the top of the window */
    /** What the bar of the window asks for: it is the title bar too (the window has none of Windows) */
    enum class ETopBarAction { None, Drag, Minimize, Close };

    inline ETopBarAction TopBar(ImTextureID Logo, float Width, float Height, const char* StatusText, ImVec4 StatusColor, const char* Versions)
    {
        ETopBarAction Action = ETopBarAction::None;
        auto* Draw = ImGui::GetWindowDrawList();
        const ImVec2 Origin = ImGui::GetWindowPos();
        // The whole bar moves the window, but its buttons, drawn after, take their own clicks
        {
            const ImVec2 Back = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(Origin);
            ImGui::SetNextItemAllowOverlap();
            ImGui::InvisibleButton("##topbar-drag", ImVec2(Width, Height));
            if (ImGui::IsItemActivated())
                Action = ETopBarAction::Drag;
            ImGui::SetCursorScreenPos(Back);
        }
        // The bar, lit in violet behind the logo as the logo is lit in pink behind its sparkles
        const ImVec2 BarEnd(Origin.x + Width, Origin.y + Height);
        Draw->AddRectFilled(Origin, BarEnd, ImGui::GetColorU32(Sidebar));
        Draw->PushClipRect(Origin, BarEnd, true);
        Glow(Draw, ImVec2(Origin.x + S(34.f), Origin.y + Height * 0.5f), S(130.f), Alpha(Violet, 0.30f));
        Draw->PopClipRect();
        // Its edge: the colors of the logo, fading out to the right
        GradientRect(Draw, ImVec2(Origin.x, BarEnd.y - 1.f), ImVec2(Origin.x + Width * 0.55f, BarEnd.y), Alpha(Pink, 0.55f), Alpha(Violet, 0.f), 0.f);
        Draw->AddLine(ImVec2(Origin.x + Width * 0.55f, BarEnd.y - 1.f), ImVec2(BarEnd.x, BarEnd.y - 1.f), ImGui::GetColorU32(Line));

        const float LogoSize = S(34.f);
        const float Left = S(16.f);
        if (Logo)
            Draw->AddImage(Logo, ImVec2(Origin.x + Left, Origin.y + (Height - LogoSize) * 0.5f),
                ImVec2(Origin.x + Left + LogoSize, Origin.y + (Height + LogoSize) * 0.5f));

        float X = Origin.x + Left + LogoSize + S(12.f);
        PushStrong(19.f);
        const ImVec2 Title = ImGui::CalcTextSize("Remix");
        const float TitleY = Origin.y + (Height - Title.y) * 0.5f;
        Draw->AddText(ImVec2(X, TitleY), ImGui::GetColorU32(Text), "Remix");
        ImGui::PopFont();
        // The sparkle of the logo, next to the name
        Sparkle(Draw, ImVec2(X + Title.x + S(6.f), TitleY + S(4.f)), S(4.f), ImGui::GetColorU32(Pink));
        X += Title.x + S(18.f);

        // "Game Server", in a pill
        PushRegular(12.5f);
        const ImVec2 Sub = ImGui::CalcTextSize("Game Server");
        const float SubH = S(22.f);
        const ImVec2 SubPos(X, Origin.y + (Height - SubH) * 0.5f);
        const ImVec2 SubEnd(X + Sub.x + S(18.f), SubPos.y + SubH);
        Draw->AddRectFilled(SubPos, SubEnd, ImGui::GetColorU32(Alpha(Violet, 0.14f)), SubH * 0.5f);
        Draw->AddRect(SubPos, SubEnd, ImGui::GetColorU32(Alpha(VioletLight, 0.22f)), SubH * 0.5f);
        Draw->AddText(ImVec2(X + S(9.f), SubPos.y + (SubH - Sub.y) * 0.5f), ImGui::GetColorU32(VioletLight), "Game Server");
        ImGui::PopFont();

        // Minimize and close, on the right: a square each, lit under the mouse (close in red)
        (void)Versions;
        float Right = Origin.x + Width - S(8.f);
        const float ButtonSize = S(30.f);
        for (int Button = 0; Button < 2; ++Button)
        {
            const bool bClose = Button == 0;
            const ImVec2 Min(Right - ButtonSize, Origin.y + (Height - ButtonSize) * 0.5f);
            const ImVec2 Max(Min.x + ButtonSize, Min.y + ButtonSize);
            const ImVec2 Back = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(Min);
            const bool Pressed = ImGui::InvisibleButton(bClose ? "##topbar-close" : "##topbar-min", ImVec2(ButtonSize, ButtonSize));
            const bool Hovered = ImGui::IsItemHovered();
            ImGui::SetCursorScreenPos(Back);
            if (Hovered)
                Draw->AddRectFilled(Min, Max, ImGui::GetColorU32(bClose ? Alpha(Red, 0.85f) : Alpha(VioletLight, 0.16f)), S(8.f));
            const ImU32 Ink = ImGui::GetColorU32(Hovered ? Text : Muted);
            const ImVec2 C((Min.x + Max.x) * 0.5f, (Min.y + Max.y) * 0.5f);
            const float Arm = S(5.f);
            if (bClose)
            {
                Draw->AddLine(ImVec2(C.x - Arm, C.y - Arm), ImVec2(C.x + Arm, C.y + Arm), Ink, S(1.5f));
                Draw->AddLine(ImVec2(C.x - Arm, C.y + Arm), ImVec2(C.x + Arm, C.y - Arm), Ink, S(1.5f));
            }
            else
                Draw->AddLine(ImVec2(C.x - Arm, C.y), ImVec2(C.x + Arm, C.y), Ink, S(1.5f));
            if (Pressed)
                Action = bClose ? ETopBarAction::Close : ETopBarAction::Minimize;
            Right -= ButtonSize + S(4.f);
        }
        Right -= S(10.f);

        // The state of the server
        const ImVec2 StatusSize = ImGui::CalcTextSize(StatusText);
        const float PillH = S(26.f);
        const float PillW = StatusSize.x + S(34.f);
        const ImVec2 Pill(Right - PillW, Origin.y + (Height - PillH) * 0.5f);
        Draw->AddRectFilled(Pill, ImVec2(Pill.x + PillW, Pill.y + PillH), ImGui::GetColorU32(Alpha(StatusColor, 0.12f)), PillH * 0.5f);
        Draw->AddRect(Pill, ImVec2(Pill.x + PillW, Pill.y + PillH), ImGui::GetColorU32(Alpha(StatusColor, 0.35f)), PillH * 0.5f);
        // Its dot breathes, a ring going out of it
        const ImVec2 DotCenter(Pill.x + S(14.f), Pill.y + PillH * 0.5f);
        const float Beat = std::fmod(static_cast<float>(ImGui::GetTime()) / 1.8f, 1.f);
        Draw->AddCircle(DotCenter, S(3.5f) + S(5.f) * EaseOut(Beat), ImGui::GetColorU32(Alpha(StatusColor, 0.55f * (1.f - Beat))), 24, S(1.2f));
        Draw->AddCircleFilled(DotCenter, S(3.5f), ImGui::GetColorU32(StatusColor), 16);
        Draw->AddText(ImVec2(Pill.x + S(24.f), Pill.y + (PillH - StatusSize.y) * 0.5f), ImGui::GetColorU32(Text), StatusText);
        return Action;
    }

    /** A number of the dashboard. [History] draws a small curve under it */
    inline void StatTile(const char* Label, const char* Value, ImVec4 ValueColor, const char* Note, float Width, float Height,
        const float* History = nullptr, int HistorySize = 0, float HistoryMax = 0.f)
    {
        const ImVec2 Pos = ImGui::GetCursorScreenPos();
        const ImVec2 End(Pos.x + Width, Pos.y + Height);
        auto* Draw = ImGui::GetWindowDrawList();
        Draw->AddRectFilled(Pos, End, ImGui::GetColorU32(Surface), S(12.f));

        if (History && HistorySize > 1 && HistoryMax > 0.f)
        {
            const float Left = Pos.x + Width * 0.5f;
            const float Right = End.x - 1.f;
            const float Bottom = End.y - S(4.f);
            const float CurveH = Height * 0.34f;
            std::vector<ImVec2> Points;
            Points.reserve(HistorySize);
            for (int I = 0; I < HistorySize; ++I)
            {
                const float Ratio = (std::min)(History[I] / HistoryMax, 1.f);
                Points.emplace_back(Left + (Right - Left) * I / (HistorySize - 1), Bottom - CurveH * Ratio);
            }
            const ImU32 Top = ImGui::GetColorU32(Alpha(ValueColor, 0.16f));
            const ImU32 Clear = ImGui::GetColorU32(Alpha(ValueColor, 0.f));
            const ImVec2 WhitePixel = ImGui::GetDrawListSharedData()->TexUvWhitePixel;
            for (int I = 0; I + 1 < HistorySize; ++I)
            {
                // Fades out toward the bottom
                Draw->PrimReserve(6, 4);
                const ImDrawIdx First = static_cast<ImDrawIdx>(Draw->_VtxCurrentIdx);
                Draw->PrimWriteIdx(First);
                Draw->PrimWriteIdx(static_cast<ImDrawIdx>(First + 1));
                Draw->PrimWriteIdx(static_cast<ImDrawIdx>(First + 2));
                Draw->PrimWriteIdx(First);
                Draw->PrimWriteIdx(static_cast<ImDrawIdx>(First + 2));
                Draw->PrimWriteIdx(static_cast<ImDrawIdx>(First + 3));
                Draw->PrimWriteVtx(Points[I], WhitePixel, Top);
                Draw->PrimWriteVtx(Points[I + 1], WhitePixel, Top);
                Draw->PrimWriteVtx(ImVec2(Points[I + 1].x, Bottom), WhitePixel, Clear);
                Draw->PrimWriteVtx(ImVec2(Points[I].x, Bottom), WhitePixel, Clear);
            }
            Draw->AddPolyline(Points.data(), HistorySize, ImGui::GetColorU32(Alpha(ValueColor, 0.8f)), 0, S(1.25f));
        }
        Draw->AddRect(Pos, End, ImGui::GetColorU32(Line), S(12.f));

        const float Pad = S(14.f);
        PushRegular(12.5f);
        Draw->AddText(ImVec2(Pos.x + Pad, Pos.y + S(11.f)), ImGui::GetColorU32(Muted), Label);
        ImGui::PopFont();

        PushStrong(22.f);
        Draw->PushClipRect(Pos, End, true);
        Draw->AddText(ImVec2(Pos.x + Pad, Pos.y + S(29.f)), ImGui::GetColorU32(ValueColor), Value);
        Draw->PopClipRect();
        ImGui::PopFont();

        if (Note && Note[0])
        {
            PushRegular(12.5f);
            Draw->AddText(ImVec2(Pos.x + Pad, Pos.y + S(61.f)), ImGui::GetColorU32(Faint), Note);
            ImGui::PopFont();
        }
        ImGui::Dummy(ImVec2(Width, Height));
    }

    /** One line of "name   value" in a card, with an optional Copy button on its right */
    inline bool InfoRow(const char* Name, const char* Value, const char* Action = nullptr, ImVec4 ValueColor = Text)
    {
        ImGui::PushID(Name);
        const float Height = S(30.f);
        const ImVec2 Pos = ImGui::GetCursorScreenPos();
        const float Width = CardRight > 0.f ? CardRight - Pos.x : ImGui::GetContentRegionAvail().x;
        ImGui::Dummy(ImVec2(Width, Height));
        auto* Draw = ImGui::GetWindowDrawList();
        const float TextY = Pos.y + (Height - ImGui::GetTextLineHeight()) * 0.5f;
        Draw->AddText(ImVec2(Pos.x, TextY), ImGui::GetColorU32(Muted), Name);
        Draw->AddText(ImVec2(Pos.x + S(140.f), TextY), ImGui::GetColorU32(ValueColor), Value);

        bool Pressed = false;
        if (Action)
        {
            const ImVec2 Back = ImGui::GetCursorScreenPos();
            const float ButtonW = ImGui::CalcTextSize(Action).x + S(18.f);
            ImGui::SetCursorScreenPos(ImVec2(Pos.x + Width - ButtonW, Pos.y + S(3.f)));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(9.f), S(2.f)));
            ImGui::PushStyleColor(ImGuiCol_Text, Muted);
            Pressed = ImGui::Button(Action, ImVec2(ButtonW, S(24.f)));
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
            ImGui::SetCursorScreenPos(Back);
        }
        ImGui::PopID();
        return Pressed;
    }

    /** The bar of a health or a shield */
    inline void Meter(ImVec2 Pos, float Width, float Ratio, ImVec4 Color)
    {
        auto* Draw = ImGui::GetWindowDrawList();
        const float Height = S(4.f);
        Draw->AddRectFilled(Pos, ImVec2(Pos.x + Width, Pos.y + Height), ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.07f)), Height * 0.5f);
        const float Filled = Width * (std::max)(0.f, (std::min)(Ratio, 1.f));
        if (Filled > 0.5f)
            Draw->AddRectFilled(Pos, ImVec2(Pos.x + Filled, Pos.y + Height), ImGui::GetColorU32(Color), Height * 0.5f);
    }

    /** A player in the list: true when clicked. [Subtitle] is under the name, the health and the shield on the right */
    inline bool PlayerRow(const void* Id, const char* Name, const char* Subtitle, bool HasStats, float Health, float Shield, float Width)
    {
        ImGui::PushID(Id);
        const float Height = S(50.f);
        const ImVec2 Pos = ImGui::GetCursorScreenPos();
        const bool Pressed = ImGui::InvisibleButton("##player", ImVec2(Width, Height));
        const bool Hovered = ImGui::IsItemHovered();
        if (Hovered)
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

        auto* Draw = ImGui::GetWindowDrawList();
        const ImVec2 End(Pos.x + Width, Pos.y + Height);
        const float Hover = Approach(ImGui::GetItemID() + 1, Hovered ? 1.f : 0.f, 16.f);
        Draw->AddRectFilled(Pos, End, ImGui::GetColorU32(Mix(SurfaceHigh, SurfaceHover, Hover)), S(9.f));
        Draw->AddRect(Pos, End, ImGui::GetColorU32(Alpha(VioletLight, 0.18f * Hover)), S(9.f));

        // The first letter of the name, in a circle
        const ImVec2 Center(Pos.x + S(26.f), Pos.y + Height * 0.5f);
        GradientRect(Draw, ImVec2(Center.x - S(15.f), Center.y - S(15.f)), ImVec2(Center.x + S(15.f), Center.y + S(15.f)), VioletDark, Pink, S(15.f));
        char Initial[2] = { Name[0] ? static_cast<char>(std::toupper(static_cast<unsigned char>(Name[0]))) : '?', 0 };
        PushStrong(14.f);
        const ImVec2 InitialSize = ImGui::CalcTextSize(Initial);
        Draw->AddText(ImVec2(Center.x - InitialSize.x * 0.5f, Center.y - InitialSize.y * 0.5f), IM_COL32_WHITE, Initial);
        const float NameX = Pos.x + S(50.f);
        Draw->AddText(ImVec2(NameX, Pos.y + S(7.f)), ImGui::GetColorU32(Text), Name);
        ImGui::PopFont();
        PushRegular(12.5f);
        Draw->AddText(ImVec2(NameX, Pos.y + S(27.f)), ImGui::GetColorU32(Faint), Subtitle);
        ImGui::PopFont();

        // The arrow
        const float ArrowX = End.x - S(16.f) + Hover * S(3.f);
        const float ArrowY = Pos.y + Height * 0.5f;
        const ImU32 ArrowColor = ImGui::GetColorU32(Mix(Faint, Text, Hover));
        Draw->AddLine(ImVec2(ArrowX - S(3.f), ArrowY - S(4.f)), ImVec2(ArrowX + S(1.f), ArrowY), ArrowColor, S(1.5f));
        Draw->AddLine(ImVec2(ArrowX + S(1.f), ArrowY), ImVec2(ArrowX - S(3.f), ArrowY + S(4.f)), ArrowColor, S(1.5f));

        if (HasStats)
        {
            const float MeterW = S(120.f);
            const float MeterX = End.x - S(32.f) - MeterW;
            Meter(ImVec2(MeterX, Pos.y + S(17.f)), MeterW, Health / 100.f, Green);
            Meter(ImVec2(MeterX, Pos.y + S(28.f)), MeterW, Shield / 100.f, Blue);
        }
        ImGui::PopID();
        return Pressed;
    }

    // Activity: what happened on the server, newest first

    struct FActivity
    {
        std::string Time;
        std::string Text;
        ImVec4 Color;
    };

    inline std::vector<FActivity> Activities;

    inline void AddActivity(const std::string& Text, ImVec4 Color = Muted)
    {
        char Time[16] = "--:--:--";
        const std::time_t Now = std::time(nullptr);
        std::tm Local{};
        if (localtime_s(&Local, &Now) == 0)
            std::strftime(Time, sizeof(Time), "%H:%M:%S", &Local);
        Activities.push_back({ Time, Text, Color });
        if (Activities.size() > 300)
            Activities.erase(Activities.begin());
    }

    inline std::string ActivityAsText()
    {
        std::string All;
        for (const FActivity& Entry : Activities)
            All += Entry.Time + "  " + Entry.Text + "\r\n";
        return All;
    }

    inline void RenderActivity(float Height)
    {
        ImGui::BeginChild("##activity", ImVec2(0.f, Height), false);
        if (Activities.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, Faint);
            ImGui::TextUnformatted("Nothing yet: eliminations, players and server events show up here.");
            ImGui::PopStyleColor();
        }
        for (auto Entry = Activities.rbegin(); Entry != Activities.rend(); ++Entry)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, Faint);
            ImGui::TextUnformatted(Entry->Time.c_str());
            ImGui::PopStyleColor();
            ImGui::SameLine(0.f, S(12.f));
            ImGui::PushStyleColor(ImGuiCol_Text, Entry->Color);
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextUnformatted(Entry->Text.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        }
        ImGui::EndChild();
    }

    // Toasts: a short message in the corner of the window

    struct FToast
    {
        std::string Text;
        ImVec4 Color;
        double Shown;
    };

    inline std::vector<FToast> Toasts;

    inline void Toast(const std::string& Text, ImVec4 Color = Violet)
    {
        Toasts.push_back({ Text, Color, ImGui::GetTime() });
        if (Toasts.size() > 4)
            Toasts.erase(Toasts.begin());
    }

    inline void RenderToasts()
    {
        const double Now = ImGui::GetTime();
        const double Life = 3.5;
        Toasts.erase(std::remove_if(Toasts.begin(), Toasts.end(), [&](const FToast& Item) { return Now - Item.Shown > Life; }), Toasts.end());

        const ImGuiViewport* Viewport = ImGui::GetMainViewport();
        auto* Draw = ImGui::GetForegroundDrawList();
        float Y = Viewport->Pos.y + Viewport->Size.y - S(18.f);
        for (auto Item = Toasts.rbegin(); Item != Toasts.rend(); ++Item)
        {
            const float Age = static_cast<float>(Now - Item->Shown);
            const float Fade = (std::min)((std::min)(Age / 0.15f, (static_cast<float>(Life) - Age) / 0.3f), 1.f);
            const ImVec2 Size = ImGui::CalcTextSize(Item->Text.c_str());
            const float Width = Size.x + S(36.f);
            const float Height = S(38.f);
            const float Right = Viewport->Pos.x + Viewport->Size.x - S(18.f);
            const ImVec2 Pos(Right - Width, Y - Height + (1.f - Fade) * S(8.f));
            Draw->AddRectFilled(Pos, ImVec2(Right, Pos.y + Height), ImGui::GetColorU32(Alpha(SurfaceHigh, Fade)), S(9.f));
            Draw->AddRect(Pos, ImVec2(Right, Pos.y + Height), ImGui::GetColorU32(Alpha(Item->Color, 0.45f * Fade)), S(9.f));
            Draw->AddCircleFilled(ImVec2(Pos.x + S(15.f), Pos.y + Height * 0.5f), S(3.5f), ImGui::GetColorU32(Alpha(Item->Color, Fade)), 14);
            Draw->AddText(ImVec2(Pos.x + S(26.f), Pos.y + (Height - Size.y) * 0.5f), ImGui::GetColorU32(Alpha(Text, Fade)), Item->Text.c_str());
            Y -= Height + S(8.f);
        }
    }

    /** "02:14:09" */
    inline std::string Clock(double Seconds)
    {
        const int Total = static_cast<int>(Seconds);
        char Text[32];
        snprintf(Text, sizeof(Text), "%02d:%02d:%02d", Total / 3600, (Total / 60) % 60, Total % 60);
        return Text;
    }
}
