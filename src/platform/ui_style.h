#pragma once

// The look of the new executable's windows (tasks/dx11-rebuild/plan.md section 2.1, D19 section 2.1): the colours, the
// Japanese font and the shared marks. New executable only (app_main.cpp); the tests never build this file. The colour values
// live here and nowhere else in the new executable (task.md C10).
struct ImGuiIO;
struct ImFont;

namespace sm {

// Which font the window text is drawn with (the first one found, plan section 2.4).
enum class UiFont { YuGothicUi, YuGothic, Meiryo, MsGothic, ImGuiDefault };
const char* uiFontName(UiFont font);

// The D19 section 2.1 colours on the current ImGui style (square corners, 1px frame, navy ground, cyan focus).
void uiApplyStyle();
// Loads the first of Yu Gothic UI, Yu Gothic, Meiryo and MS Gothic from the Windows fonts folder at size px; with none (or
// with fontMissing, the --font-missing check of task.md C8) ImGui's own font, so the game goes on without Japanese.
UiFont uiLoadFont(ImGuiIO& io,float px,bool fontMissing);
// The title screen's lettering (tasks/title-screen): Yu Mincho Demibold, then Yu Mincho, from the Windows fonts folder. Call
// after uiLoadFont (the window font stays the default). uiTitleFont is null with neither face (or with fontMissing): the
// title is then set in the window font.
void uiLoadTitleFont(ImGuiIO& io,bool fontMissing);
ImFont* uiTitleFont();

// The colour of the ground behind every window (the clear colour of the frame), as 0..1 RGBA.
void uiClearColor(float rgba[4]);
// The window ground (ImGuiCol_WindowBg) as 0..1 RGBA: the palette scene's expected pixel is this over the clear colour.
void uiWindowGround(float rgba[4]);
unsigned int uiGold();   // the title text (#E5C158), ImU32
unsigned int uiCyan();   // the focus and the selection, ImU32
// The window contents' colours (A0 mock, D19 section 2.1), ImU32. Gold and Cyan are uiGold and uiCyan.
enum class UiTone { Gold, Cyan, Text, Muted, Line, Track, Grid, Ground, Red, RedSoft, RedFaint, Amber, Violet, VioletFaint,
                    CyanFaint, Space, Star, Nebula };
unsigned int uiTone(UiTone tone);
// The same colour with its alpha replaced (0..255): the map's bands, stars and contours fade one tone, never a new colour.
unsigned int uiToneAlpha(UiTone tone,int alpha);

// ImGui::Begin with the title text in gold; end it with ImGui::End() as usual. flags: ImGuiWindowFlags.
bool uiBegin(const char* name,bool* open=nullptr,int flags=0);
// P2 U2e (tasks/p2-u2e, plan U2 "UI の枠、勢力ごと"): the player's faction for the windows' frame - -1 none (the title and the
// setup screens: gold), 0 the first faction (the empire: red since 2026-11-26, a small diamond), 1 the other (the alliance: cyan, a small bar).
// The marks follow the collar pins of the portraits (docs/g4exlike-art-style-detailed-design.md section 3). Drawn shapes only.
void uiSetFactionAccent(int faction);
int uiFactionAccent();
unsigned int uiAccent();   // the frame colour of the faction set (uiGold with none)
// The L-shaped sight marks in the current window's four corners (call last, before ImGui::End); with a faction set, its small
// mark at the middle of the top edge too.
void uiCornerMarks(unsigned int color=uiAccent(),float length=10.0f);
// A 3px vertical band at the cursor's left edge, height high (a card's urgency or field colour).
void uiCardBand(unsigned int color,float height);

}  // namespace sm
