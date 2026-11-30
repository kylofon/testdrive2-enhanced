// launcher.cpp -- the launcher window.
#include "launcher.h"

#include <wx/artprov.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dialog.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/hyperlink.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/settings.h>
#include <wx/simplebook.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/statbmp.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#ifdef __WXMSW__
#include <wx/msw/wrapcctl.h>
#include <shellapi.h>
#endif

#include "icon.h"
#include "keys.h"
#include "settings.h"
#include "version.h"

const char* const APP_TITLE = "Test Drive II Enhanced";

namespace {

const char* const WEBSITE = "https://kkania.com";
const char* const SUPPORT = "https://buymeacoffee.com/krzysztofkania";
const char* const SECTION = "Game";

const int MIN_SCALE = 1, MAX_SCALE = 6, DEFAULT_SCALE = 3;
const int MIN_RES = 1, MAX_RES = 8, DEFAULT_RES = 4;
const int MIN_DISTANCE = 60, MAX_DISTANCE = 240, DEFAULT_DISTANCE = 180;
// The game's speed: timer ticks (100 a second) per simulation step (testdrive2-enhanced --sim-ticks); the original: 10.
const int MIN_SIM_TICKS = 3, MAX_SIM_TICKS = 20, DEFAULT_SIM_TICKS = 7;
const int ID_KEYS = wxID_HIGHEST + 1, ID_ABOUT = wxID_HIGHEST + 2, ID_START = wxID_HIGHEST + 3,
          ID_OPTIONS = wxID_HIGHEST + 4, ID_GRAPHICS = wxID_HIGHEST + 5;
// The book's pages.
const int PAGE_MAIN = 0, PAGE_KEYS = 1, PAGE_START = 2, PAGE_OPTIONS = 3, PAGE_GRAPHICS = 4;
// The Game settings menu's items, disabled while a page is open.
const int SETTINGS_ITEMS[] = {ID_START, ID_OPTIONS, ID_GRAPHICS, ID_KEYS};
// The window's client width (DIP) on every page, and on the pages that need more (Key bindings).
const int PAGE_WIDTH = 520, WIDE_PAGE_WIDTH = 780;

#ifdef __WXMSW__
HRESULT CALLBACK AboutCallback(HWND hwnd, UINT msg, WPARAM, LPARAM lp, LONG_PTR) {
    if (msg == TDN_HYPERLINK_CLICKED)
        ShellExecuteW(hwnd, L"open", reinterpret_cast<LPCWSTR>(lp), nullptr, nullptr, SW_SHOWNORMAL);
    return S_OK;
}
#else
// A label and a link on one line, for the portable About box.
void AddLink(wxWindow* parent, wxSizer* sizer, const wxString& label, const wxString& text, const wxString& url) {
    auto* line = new wxBoxSizer(wxHORIZONTAL);
    line->Add(new wxStaticText(parent, wxID_ANY, label + " "), 0, wxALIGN_CENTER_VERTICAL);
    line->Add(new wxHyperlinkCtrl(parent, wxID_ANY, text, url), 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(line);
}
#endif

// The blue (i) icon with `text` as its tooltip, for explanations that would otherwise be extra lines.
wxStaticBitmap* InfoIcon(wxWindow* parent, const wxString& text) {
    auto* icon = new wxStaticBitmap(parent, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_INFORMATION, wxART_MENU));
    icon->SetToolTip(text);
    return icon;
}

// Adds an (i) icon at the end of a row.
void AddInfo(wxWindow* parent, wxSizer* row, const wxString& text) {
    row->Add(InfoIcon(parent, text), 0, wxALIGN_CENTER_VERTICAL | wxLEFT, parent->FromDIP(6));
}

// A label, a text field and a Browse button in a row of a two-column grid.
wxTextCtrl* PathRow(wxWindow* parent, wxFlexGridSizer* grid, const wxString& label, const wxString& tip,
                    wxButton** browse) {
    grid->Add(new wxStaticText(parent, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    auto* text = new wxTextCtrl(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(parent->FromDIP(300), -1));
    text->SetToolTip(tip);
    *browse = new wxButton(parent, wxID_ANY, "B&rowse...");
    row->Add(text, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, parent->FromDIP(8));
    row->Add(*browse, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(row, 1, wxEXPAND);
    return text;
}

// A label and a choice in a row of a two-column grid.
wxChoice* ChoiceRow(wxWindow* parent, wxFlexGridSizer* grid, const wxString& label, const wxString& tip) {
    grid->Add(new wxStaticText(parent, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto* choice = new wxChoice(parent, wxID_ANY, wxDefaultPosition, wxSize(parent->FromDIP(220), -1));
    choice->SetToolTip(tip);
    grid->Add(choice, 0, wxALIGN_CENTER_VERTICAL);
    return choice;
}

// A settings page with a single section: its controls from the top margin (no heading), then the buttons.
void LayoutPage(wxWindow* page, wxSizer* content, wxSizer* buttons) {
    const int margin = page->FromDIP(12);
    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(content, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(buttons, 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
}

// The window's client size for a page: the same width on every page (the wide one where `wide`, more only if
// the page can't fit even in that) and the page's own height.
wxSize FitWidth(wxWindow* page, bool wide) {
    const wxSize best = page->GetBestSize();
    return wxSize(wxMax(best.x, page->FromDIP(wide ? WIDE_PAGE_WIDTH : PAGE_WIDTH)), best.y);
}

// The values of the check boxes, choices and spin controls in a window, in order, and putting them back.
void GetValues(wxWindow* window, std::vector<int>& values) {
    for (wxWindow* w : window->GetChildren()) {
        if (auto* check = wxDynamicCast(w, wxCheckBox))
            values.push_back(check->GetValue() ? 1 : 0);
        else if (auto* choice = wxDynamicCast(w, wxChoice))
            values.push_back(choice->GetSelection());
        else if (auto* spin = wxDynamicCast(w, wxSpinCtrl))
            values.push_back(spin->GetValue());
        GetValues(w, values);
    }
}

void SetValues(wxWindow* window, const std::vector<int>& values, size_t& next) {
    for (wxWindow* w : window->GetChildren()) {
        if (next >= values.size()) return;
        if (auto* check = wxDynamicCast(w, wxCheckBox))
            check->SetValue(values[next++] != 0);
        else if (auto* choice = wxDynamicCast(w, wxChoice))
            choice->SetSelection(values[next++]);
        else if (auto* spin = wxDynamicCast(w, wxSpinCtrl))
            spin->SetValue(values[next++]);
        SetValues(w, values, next);
    }
}

// Fills a car list: "Default" first, then the cars; selects `code` (Default when it isn't there).
void FillCarChoice(wxChoice* choice, const std::vector<Car>& cars, wxString& code) {
    choice->Clear();
    choice->Append("Default (the game's last choice)");
    int pick = 0;
    for (size_t i = 0; i < cars.size(); ++i) {
        choice->Append(wxString::Format("%s (%s)", cars[i].name, cars[i].code.Upper()));
        if (cars[i].code.CmpNoCase(code) == 0) pick = static_cast<int>(i) + 1;
    }
    choice->SetSelection(pick);
    if (pick == 0) code.clear();
}

}  // namespace

LauncherFrame::LauncherFrame()
    : wxFrame(nullptr, wxID_ANY, APP_TITLE, wxDefaultPosition, wxDefaultSize,
              wxDEFAULT_FRAME_STYLE & ~(wxRESIZE_BORDER | wxMAXIMIZE_BOX)) {
    SetIcons(AppIcons());
    topmost_ = settings::GetInt("Preferences", "AlwaysOnTop", 0) != 0;
    if (topmost_) SetWindowStyleFlag(GetWindowStyleFlag() | wxSTAY_ON_TOP);

    bindings_ = keys::Load();
    edited_ = bindings_;

    // The launcher and, in its place while one is open, the settings pages (PAGE_*).
    book_ = new wxSimplebook(this);
    book_->AddPage(CreateMainPage(book_), "Game");
    book_->AddPage(CreateKeysPage(book_), "Key bindings");
    book_->AddPage(CreateStartPage(book_), "Start");
    book_->AddPage(CreateOptionsPage(book_), "Options");
    book_->AddPage(CreateGraphicsPage(book_), "Graphics");
    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(book_, 1, wxEXPAND);
    SetSizer(all);
    CreateMenus();

    // Settings from the last run.
    wxString dir = settings::GetString(SECTION, "GameFolder", "");
    wxString program = settings::GetString(SECTION, "Program", "");
    folder_->ChangeValue(dir.empty() ? DefaultGameDir() : dir);
    program_->ChangeValue(program.empty() ? DefaultProgram() : program);
    quick_->SetValue(settings::GetInt(SECTION, "QuickStart", 0) != 0);
    sceneryCode_ = settings::GetString(SECTION, "Scenery", "");
    stageNumber_ = settings::GetInt(SECTION, "Stage", 0);
    race_->SetSelection(settings::GetInt(SECTION, "AgainstOpponent", 0) != 0 ? 1 : 0);
    carCode_ = settings::GetString(SECTION, "Car", "");
    opponentCode_ = settings::GetString(SECTION, "Opponent", "");
    scale_->SetSelection(
        wxMax(MIN_SCALE, wxMin(MAX_SCALE, settings::GetInt(SECTION, "Scale", DEFAULT_SCALE))) - MIN_SCALE);
    resScale_->SetSelection(wxMax(MIN_RES, wxMin(MAX_RES, settings::GetInt(SECTION, "ResScale", DEFAULT_RES))) - MIN_RES);
    distance_->SetValue(settings::GetInt(SECTION, "DrawDistance", DEFAULT_DISTANCE));
    speed_->SetValue(wxMax(MIN_SIM_TICKS, wxMin(MAX_SIM_TICKS, settings::GetInt(SECTION, "GameSpeed", DEFAULT_SIM_TICKS))));
    road_->SetValue(settings::GetInt(SECTION, "EnhancedRoad", 1) != 0);
    sides_->SetValue(settings::GetInt(SECTION, "EnhancedSides", 1) != 0);
    mix_->SetValue(settings::GetInt(SECTION, "MixCars", 0) != 0);
    valley_->SetValue(settings::GetInt(SECTION, "Valley", 0) != 0);
    detail_->SetValue(settings::GetInt(SECTION, "DetailMax", 1) != 0);
    position_->SetValue(settings::GetInt(SECTION, "ShowPosition", 0) != 0);
    classic_->SetValue(settings::GetInt(SECTION, "Classic", 0) != 0);
    loading_ = false;
    Reload();

    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent& event) {
        if (event.GetActive()) Reload();  // files may have been copied in meanwhile
        event.Skip();
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
        Save();
        Destroy();
    });
    // Esc leaves a settings page without keeping its changes.
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
        if (event.GetKeyCode() == WXK_ESCAPE && !event.HasAnyModifiers() && book_->GetSelection() != PAGE_MAIN)
            ClosePage(false);
        else
            event.Skip();
    });

    FitPage();
    if (!settings::RestoreWindowPosition(SECTION, this)) Centre();
}

wxWindow* LauncherFrame::CreateMainPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(12), gap = FromDIP(8), small = FromDIP(4);

    // Game files
    auto* filesBox = new wxStaticBoxSizer(wxVERTICAL, page, "Game files");
    wxWindow* fb = filesBox->GetStaticBox();
    auto* filesGrid = new wxFlexGridSizer(2, gap, gap);
    filesGrid->AddGrowableCol(1);
    wxButton* browseFolder = nullptr;
    wxButton* browseProgram = nullptr;
    folder_ = PathRow(fb, filesGrid, "&Folder:", "The folder with the original game's files.", &browseFolder);
    program_ = PathRow(fb, filesGrid, "&Program:", "testdrive2-enhanced, the game.", &browseProgram);
    auto* statusRow = new wxBoxSizer(wxHORIZONTAL);
    statusIcon_ = new wxStaticBitmap(fb, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_WARNING, wxART_MENU));
    statusNote_ = new wxStaticText(fb, wxID_ANY, wxEmptyString);
    statusRow->Add(statusIcon_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, small);
    statusRow->Add(statusNote_, 1, wxALIGN_CENTER_VERTICAL);
    filesBox->Add(filesGrid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, gap);
    filesBox->Add(statusRow, 0, wxEXPAND | wxALL, gap);
    folder_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (!loading_) Reload();
    });
    program_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (!loading_) UpdateState();
    });
    browseFolder->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { BrowseFolder(); });
    browseProgram->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { BrowseProgram(); });

    // Buttons
    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    play_ = new wxButton(page, wxID_ANY, "&Play");
    auto* close = new wxButton(page, wxID_CLOSE, "Close");
    buttons->AddStretchSpacer();
    buttons->Add(play_, 0, wxRIGHT, gap);
    buttons->Add(close);
    play_->SetDefault();
    play_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Play(); });
    close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(filesBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(buttons, 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

wxWindow* LauncherFrame::CreateStartPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int gap = FromDIP(8);

    auto* content = new wxBoxSizer(wxVERTICAL);
    quick_ = new wxCheckBox(page, wxID_ANY, "Start a &race with no intro, menus or difficulty screen");
    quick_->SetToolTip("Load straight into track.");
    auto* quickRow = new wxBoxSizer(wxHORIZONTAL);
    quickRow->Add(quick_, 0, wxALIGN_CENTER_VERTICAL);
    AddInfo(page, quickRow, "How the game starts: with its intro and menus, or a race at once.");
    content->Add(quickRow);
    auto* startGrid = new wxFlexGridSizer(2, gap, gap);
    scenery_ = ChoiceRow(page, startGrid, "S&cenery:", "Default: the scenery last chosen in the game's menu.");
    stage_ = ChoiceRow(page, startGrid, "&Stage:", "The stage the race starts on.");
    race_ = ChoiceRow(page, startGrid, "Race &against:", "The game's two modes: against the clock or the opponent.");
    race_->Append("The clock");
    race_->Append("The opponent");
    car_ = ChoiceRow(page, startGrid, "&Car:", "Your car, as if chosen in the game's menu.");
    opponent_ = ChoiceRow(page, startGrid, "&Opponent:", "The opponent's car, as if chosen in the game's menu.");
    content->Add(startGrid, 0, wxTOP, gap);
    quick_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { UpdateState(); });
    scenery_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        const int i = scenery_->GetSelection();
        sceneryCode_ = i > 0 ? sceneries_[i - 1].code : wxString();
        FillStages();
    });
    stage_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        const int i = scenery_->GetSelection(), k = stage_->GetSelection();
        if (i > 0 && k >= 0) stageNumber_ = sceneries_[i - 1].stages[k];
    });
    race_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { UpdateState(); });
    car_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        const int i = car_->GetSelection();
        carCode_ = i > 0 ? cars_[i - 1].code : wxString();
    });
    opponent_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        const int i = opponent_->GetSelection();
        opponentCode_ = i > 0 ? opponents_[i - 1].code : wxString();
    });

    LayoutPage(page, content, PageButtons(page));
    return page;
}

wxWindow* LauncherFrame::CreateOptionsPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int gap = FromDIP(8), small = FromDIP(4);

    auto* content = new wxBoxSizer(wxVERTICAL);
    auto* speedRow = new wxBoxSizer(wxHORIZONTAL);
    speedRow->Add(new wxStaticText(page, wxID_ANY, "&Game speed:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    speed_ = new wxSpinCtrl(page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(64), -1),
                            wxSP_ARROW_KEYS, MIN_SIM_TICKS, MAX_SIM_TICKS, DEFAULT_SIM_TICKS);
    speed_->SetToolTip("Timer ticks (100 a second) per simulation step. The game moves every car once per step, so "
                       "fewer ticks make everything faster. The race clock always counts real seconds. The original "
                       "steps every 10 ticks; with the smooth picture the road then seems to pass slowly; 7 (the "
                       "default) makes it feel as it did on the jerky original.");
    speedRow->Add(speed_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    speedRow->Add(new wxStaticText(page, wxID_ANY, "ticks a step"), 0, wxALIGN_CENTER_VERTICAL);
    AddInfo(page, speedRow, "The game's speed, the position display and the classic road view.");
    content->Add(speedRow);
    position_ = new wxCheckBox(page, wxID_ANY, "Show the &position (F9 switches it on and off)");
    position_->SetToolTip("The stage, road unit and lateral position in the top left corner of the road view, e.g. "
                          "\"CCC0 790 X160\", to quote when reporting a place.");
    content->Add(position_, 0, wxTOP, gap);
    classic_ = new wxCheckBox(page, wxID_ANY, "C&lassic: the original road view at 15 frames a second");
    classic_->SetToolTip("The original renderer, for comparison. The position and the Graphics page's options "
                         "other than the window size do not apply.");
    content->Add(classic_, 0, wxTOP, small);
    classic_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { UpdateState(); });

    LayoutPage(page, content, PageButtons(page));
    return page;
}

wxWindow* LauncherFrame::CreateGraphicsPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int gap = FromDIP(8), small = FromDIP(4);

    auto* content = new wxBoxSizer(wxVERTICAL);
    auto* grid = new wxFlexGridSizer(2, gap, gap);
    grid->Add(new wxStaticText(page, wxID_ANY, "&Window size:"), 0, wxALIGN_CENTER_VERTICAL);
    scale_ = new wxChoice(page, wxID_ANY);
    for (int s = MIN_SCALE; s <= MAX_SCALE; ++s) scale_->Append(wxString::Format(L"%d × %d", 320 * s, 240 * s));
    scale_->SetToolTip("The window's size when the game starts. Alt+Enter switches to full screen.");
    auto* scaleRow = new wxBoxSizer(wxHORIZONTAL);
    scaleRow->Add(scale_, 0, wxALIGN_CENTER_VERTICAL);
    AddInfo(page, scaleRow,
            "The window and the enhanced road view. With Classic (under Options) only the window size applies.");
    grid->Add(scaleRow, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(new wxStaticText(page, wxID_ANY, "R&esolution:"), 0, wxALIGN_CENTER_VERTICAL);
    auto* resRow = new wxBoxSizer(wxHORIZONTAL);
    resScale_ = new wxChoice(page, wxID_ANY);
    for (int s = MIN_RES; s <= MAX_RES; ++s) resScale_->Append(wxString::Format(L"%d × %d", 320 * s, 200 * s));
    resScale_->SetToolTip("The resolution the road is drawn at. Lower it on a slower computer.");
    resRow->Add(resScale_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    resRow->Add(new wxStaticText(page, wxID_ANY, L"the original: 320 × 200"), 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(resRow, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(new wxStaticText(page, wxID_ANY, "&Draw distance:"), 0, wxALIGN_CENTER_VERTICAL);
    auto* distRow = new wxBoxSizer(wxHORIZONTAL);
    distance_ = new wxSpinCtrl(page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(64), -1),
                               wxSP_ARROW_KEYS, MIN_DISTANCE, MAX_DISTANCE, DEFAULT_DISTANCE);
    distance_->SetToolTip("How far ahead the road is drawn: 60 road units as in the original, up to 240.");
    distRow->Add(distance_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    distRow->Add(new wxStaticText(page, wxID_ANY, "road units ahead"), 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(distRow, 0, wxALIGN_CENTER_VERTICAL);
    content->Add(grid);
    auto* checks = new wxBoxSizer(wxVERTICAL);
    auto addCheck = [&](const wxString& label, const wxString& tip) {
        auto* check = new wxCheckBox(page, wxID_ANY, label);
        check->SetToolTip(tip);
        checks->Add(check, 0, wxTOP, small);
        return check;
    };
    road_ = addCheck("Enhanced r&oad: lighter and darker bands across the road",
                     "The road and its shoulders alternate between a lighter and a darker shade every two road "
                     "units, so it feels faster. Off: the original's plain road.");
    sides_ = addCheck("Enhanced side scener&y: the bands carry on beside the road",
                      "The ground beside the road (grass, sand, earth) alternates between a lighter and a darker "
                      "shade with the road's shoulders.");
    mix_ = addCheck("M&ix cars between sceneries",
                    "Some of the traffic is drawn as the other sceneries' cars: the Beetle and the grey Saab in "
                    "California and the Master Scenery, the Mercedes in Europe. At least one of each of the "
                    "scenery's own cars stays on every stage.");
    valley_ = addCheck("&Valley floor far below drop-offs",
                       "Off: the sky continues below the cliffs beside the road, as in the original.");
    detail_ = addCheck("&Most detailed sprites at every distance",
                       "Cars and roadside objects use their largest sprite, scaled to their true size. Off: the "
                       "sprite size is chosen by distance, as in the original.");
    content->Add(checks, 0, wxTOP, gap - small);

    LayoutPage(page, content, PageButtons(page));
    return page;
}

wxSizer* LauncherFrame::PageButtons(wxWindow* page) {
    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    auto* apply = new wxButton(page, wxID_APPLY, "&Apply");
    apply->SetToolTip("Keep these settings and go back.");
    auto* cancel = new wxButton(page, wxID_CANCEL, "Cancel");
    cancel->SetToolTip("Go back without changing the settings (Esc).");
    buttons->AddStretchSpacer();
    buttons->Add(apply, 0, wxRIGHT, FromDIP(8));
    buttons->Add(cancel);
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ClosePage(true); });
    cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ClosePage(false); });
    return buttons;
}

wxWindow* LauncherFrame::CreateKeysPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(12), gap = FromDIP(8), small = FromDIP(4);

    auto* heading = new wxStaticText(page, wxID_ANY, "Key bindings");
    heading->SetFont(GetFont().Bold().Scaled(1.2f));
    auto* headingRow = new wxBoxSizer(wxHORIZONTAL);
    headingRow->Add(heading, 0, wxALIGN_CENTER_VERTICAL);
    AddInfo(page, headingRow,
            "Click a key to change it. Keys are the keyboard's places, whatever its layout. They apply while you "
            "drive; the menus keep the game's own keys.");

    // A box per group with a label and a key button per action, and the keys that can't be changed.
    wxStaticBoxSizer* boxes[keys::GROUP_COUNT];
    wxFlexGridSizer* grids[keys::GROUP_COUNT];
    for (int g = 0; g < keys::GROUP_COUNT; ++g) {
        boxes[g] = new wxStaticBoxSizer(wxVERTICAL, page, keys::GROUP_TITLES[g]);
        grids[g] = new wxFlexGridSizer(2, small, gap);
        grids[g]->AddGrowableCol(1);
        boxes[g]->Add(grids[g], 0, wxEXPAND | wxALL, gap);
    }
    for (int i = 0; i < keys::ACTION_COUNT; ++i) {
        const keys::Action& a = keys::ACTIONS[i];
        wxWindow* box = boxes[a.group]->GetStaticBox();
        grids[a.group]->Add(new wxStaticText(box, wxID_ANY, a.label), 0, wxALIGN_CENTER_VERTICAL);
        auto* button = new wxButton(box, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(120), -1));
        button->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) { ChangeKey(i); });
        grids[a.group]->Add(button, 0, wxEXPAND);
        keyButtons_.push_back(button);
    }
    auto* fixedBox = new wxStaticBoxSizer(wxVERTICAL, page, "Keys that keep their job");
    wxWindow* xb = fixedBox->GetStaticBox();
    auto* fixedGrid = new wxFlexGridSizer(2, small, FromDIP(16));
    for (int i = 0; i < keys::FIXED_COUNT; ++i) {
        fixedGrid->Add(new wxStaticText(xb, wxID_ANY, keys::FIXED[i].keys));
        fixedGrid->Add(new wxStaticText(xb, wxID_ANY, keys::FIXED[i].what));
    }
    fixedBox->Add(fixedGrid, 0, wxALL, gap);

    // Two columns, to fit the wide page: driving and the gearbox, then the game's keys and the fixed ones.
    auto* first = new wxBoxSizer(wxVERTICAL);
    first->Add(boxes[keys::DRIVING], 0, wxEXPAND);
    first->Add(boxes[keys::CAR], 0, wxEXPAND | wxTOP, margin);
    auto* last = new wxBoxSizer(wxVERTICAL);
    last->Add(boxes[keys::GAME], 0, wxEXPAND);
    last->Add(fixedBox, 0, wxEXPAND | wxTOP, margin);
    auto* columns = new wxBoxSizer(wxHORIZONTAL);
    columns->Add(first, 1, wxEXPAND);
    columns->Add(last, 1, wxEXPAND | wxLEFT, margin);

    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    auto* defaults = new wxButton(page, wxID_ANY, "&Default");
    defaults->SetToolTip("Put every key back as the game has it.");
    auto* apply = new wxButton(page, wxID_APPLY, "&Apply");
    apply->SetToolTip("Keep these keys and go back.");
    auto* cancel = new wxButton(page, wxID_CANCEL, "Cancel");
    cancel->SetToolTip("Go back without changing the keys (Esc).");
    buttons->Add(defaults);
    buttons->AddStretchSpacer();
    buttons->Add(apply, 0, wxRIGHT, gap);
    buttons->Add(cancel);
    defaults->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        edited_ = keys::Defaults();
        ShowEditedKeys();
    });
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ClosePage(true); });
    cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ClosePage(false); });

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(headingRow, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(columns, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(buttons, 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

void LauncherFrame::CreateMenus() {
    auto* file = new wxMenu;
    file->Append(wxID_PREFERENCES, wxString::FromUTF8("&Preferences…"));
    file->AppendSeparator();
    file->Append(wxID_EXIT, "E&xit	Alt+F4");
    auto* settingsMenu = new wxMenu;
    settingsMenu->Append(ID_START, wxString::FromUTF8("&Start…"));
    settingsMenu->Append(ID_OPTIONS, wxString::FromUTF8("&Options…"));
    settingsMenu->Append(ID_GRAPHICS, wxString::FromUTF8("&Graphics…"));
    settingsMenu->Append(ID_KEYS, wxString::FromUTF8("&Key bindings…"));

    auto* bar = new wxMenuBar;
    bar->Append(file, "&File");
    bar->Append(settingsMenu, "&Game settings");
#ifndef __WXMSW__
    auto* about = new wxMenu;
    about->Append(ID_ABOUT, wxString::FromUTF8("&About ") + APP_TITLE + wxString::FromUTF8("…"));
    bar->Append(about, "A&bout");
#endif
    SetMenuBar(bar);
#ifdef __WXMSW__
    // A top-level About item that acts straight away, which wxWidgets menus
    // can't express; MSWWindowProc handles its command.
    const HMENU native = static_cast<HMENU>(bar->GetHMenu());
    AppendMenuW(native, MF_STRING, ID_ABOUT, L"A&bout");
    DrawMenuBar(static_cast<HWND>(GetHWND()));
#endif

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Preferences(); }, wxID_PREFERENCES);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_START); }, ID_START);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_OPTIONS); }, ID_OPTIONS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_GRAPHICS); }, ID_GRAPHICS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OpenPage(PAGE_KEYS); }, ID_KEYS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { About(); }, ID_ABOUT);
}

#ifdef __WXMSW__
WXLRESULT LauncherFrame::MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam) {
    if (msg == WM_COMMAND && LOWORD(wParam) == ID_ABOUT && lParam == 0) {
        CallAfter([this] { About(); });
        return 0;
    }
    return wxFrame::MSWWindowProc(msg, wParam, lParam);
}
#endif

void LauncherFrame::FitPage() {
    SetClientSize(FitWidth(book_->GetCurrentPage(), book_->GetSelection() == PAGE_KEYS));
}

void LauncherFrame::OpenPage(int page) {
    if (book_->GetSelection() != PAGE_MAIN) return;
    wxWindow* focus = nullptr;
    if (page == PAGE_KEYS) {
        edited_ = bindings_;
        ShowEditedKeys();
        focus = keyButtons_.front();
    } else if (page == PAGE_START) {
        startSaved_.quick = quick_->GetValue();
        startSaved_.race = race_->GetSelection();
        startSaved_.scenery = sceneryCode_;
        startSaved_.stage = stageNumber_;
        startSaved_.car = carCode_;
        startSaved_.opponent = opponentCode_;
        focus = quick_;
    } else {
        optionValues_.clear();
        GetValues(book_->GetPage(page), optionValues_);
        focus = page == PAGE_OPTIONS ? static_cast<wxWindow*>(speed_) : scale_;
    }
    book_->ChangeSelection(page);
    FitPage();
    for (int id : SETTINGS_ITEMS) GetMenuBar()->Enable(id, false);
    SetDefaultItem(book_->GetPage(page)->FindWindow(wxID_APPLY));
    focus->SetFocus();
}

void LauncherFrame::ClosePage(bool apply) {
    const int page = book_->GetSelection();
    if (page == PAGE_MAIN) return;
    if (page == PAGE_KEYS) {
        if (apply) {
            bindings_ = edited_;
            keys::Save(bindings_);
        }
    } else if (!apply && page == PAGE_START) {
        quick_->SetValue(startSaved_.quick);
        race_->SetSelection(startSaved_.race);
        sceneryCode_ = startSaved_.scenery;
        stageNumber_ = startSaved_.stage;
        carCode_ = startSaved_.car;
        opponentCode_ = startSaved_.opponent;
        Reload();  // the lists select the codes again
    } else if (!apply) {
        size_t next = 0;
        SetValues(book_->GetPage(page), optionValues_, next);
        UpdateState();
    }
    book_->ChangeSelection(PAGE_MAIN);
    FitPage();
    for (int id : SETTINGS_ITEMS) GetMenuBar()->Enable(id, true);
    SetDefaultItem(play_);
    play_->SetFocus();
    if (apply && page != PAGE_KEYS) Save();
}

void LauncherFrame::ShowEditedKeys() {
    for (int i = 0; i < keys::ACTION_COUNT; ++i) {
        const wxString name = keys::Name(edited_[i]);
        // Buttons treat '&' as a mnemonic marker.
        wxString label = name;
        label.Replace("&", "&&");
        keyButtons_[i]->SetLabel(label);
        keyButtons_[i]->SetToolTip(wxString::Format("%s: %s. Click to change it.", keys::ACTIONS[i].label, name));
        // A key that differs from the game's own stands out.
        wxFont font = keyButtons_[i]->GetParent()->GetFont();
        if (edited_[i] != keys::ACTIONS[i].def) font.MakeBold();
        keyButtons_[i]->SetFont(font);
    }
    book_->GetPage(PAGE_KEYS)->Layout();
}

void LauncherFrame::ChangeKey(int action) {
    const wxString label = keys::ACTIONS[action].label;
    const int key = keys::AskKey(this, label);
    if (key < 0 || key == edited_[action]) return;
    if (key != 0) {
        for (int other = 0; other < keys::ACTION_COUNT; ++other) {
            if (other == action || edited_[other] != key) continue;
            const wxString question = wxString::Format(
                "%s is already the key for %s.\n\nUse it for %s instead? %s will have no key.", keys::Name(key),
                keys::ACTIONS[other].label, label, keys::ACTIONS[other].label);
            if (wxMessageBox(question, "Key bindings", wxYES_NO | wxICON_QUESTION, this) != wxYES) return;
            edited_[other] = 0;
        }
    }
    edited_[action] = key;
    ShowEditedKeys();
}

void LauncherFrame::Preferences() {
    wxDialog dialog(this, wxID_ANY, "Preferences");
    auto* all = new wxBoxSizer(wxVERTICAL);
    auto* topmost = new wxCheckBox(&dialog, wxID_ANY, "Always on &top");
    topmost->SetValue(topmost_);
    topmost->SetToolTip("Keep the launcher above other windows.");
    all->Add(topmost, 0, wxALL, dialog.FromDIP(12));
    all->Add(dialog.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM,
             dialog.FromDIP(12));
    dialog.SetSizerAndFit(all);
    dialog.SetMinSize(wxSize(dialog.FromDIP(300), -1));
    dialog.Fit();
    dialog.CentreOnParent();
    topmost->SetFocus();
    if (dialog.ShowModal() != wxID_OK) return;
    if (topmost->GetValue() != topmost_) SetTopmost(topmost->GetValue());
}

void LauncherFrame::SetTopmost(bool on) {
    topmost_ = on;
    const long style = GetWindowStyleFlag();
    SetWindowStyleFlag(on ? style | wxSTAY_ON_TOP : style & ~wxSTAY_ON_TOP);
    settings::SetInt("Preferences", "AlwaysOnTop", on ? 1 : 0);
}

void LauncherFrame::Reload() {
    const wxString dir = folder_->GetValue();
    sceneries_ = ReadSceneries(dir);
    scenery_->Clear();
    scenery_->Append("Default (the game's last choice)");
    int pick = 0;
    for (size_t i = 0; i < sceneries_.size(); ++i) {
        scenery_->Append(wxString::Format("%s (%s)", sceneries_[i].name, sceneries_[i].code.Upper()));
        if (sceneries_[i].code.CmpNoCase(sceneryCode_) == 0) pick = static_cast<int>(i) + 1;
    }
    scenery_->SetSelection(pick);
    sceneryCode_ = pick > 0 ? sceneries_[pick - 1].code : wxString();
    FillStages();
    FillCars();
    UpdateState();
}

void LauncherFrame::FillStages() {
    stage_->Clear();
    const int i = scenery_->GetSelection();
    if (i > 0) {
        const Scenery& s = sceneries_[i - 1];
        int pick = 0;
        for (size_t k = 0; k < s.stages.size(); ++k) {
            stage_->Append(wxString::Format("Stage %d (%s)", s.stages[k] + 1, StageCode(s, s.stages[k])));
            if (s.stages[k] == stageNumber_) pick = static_cast<int>(k);
        }
        stage_->SetSelection(pick);
        stageNumber_ = s.stages[pick];
    } else {
        stage_->Append("Stage 1");  // the game's own scenery starts at its first stage
        stage_->SetSelection(0);
    }
    UpdateState();
}

void LauncherFrame::FillCars() {
    const wxString dir = folder_->GetValue();
    cars_ = ReadCars(dir);
    opponents_.clear();
    for (const Car& c : cars_)
        if (c.opponent) opponents_.push_back(c);
    FillCarChoice(car_, cars_, carCode_);
    FillCarChoice(opponent_, opponents_, opponentCode_);
}

void LauncherFrame::UpdateState() {
    const wxString dir = folder_->GetValue(), program = program_->GetValue();
    const bool haveProgram = wxFileName::FileExists(program);
    wxString note;
    if (!FilePresent(dir, "SCENES.DAT") || !FilePresent(dir, "CARS.DAT"))
        note = "This folder needs the game's files: CARS.DAT, SCENES.DAT, TD2EGA.EXE and the rest.";
    else if (sceneries_.empty())
        note = "SCENES.DAT lists no scenery whose stage files are in this folder.";
    else if (cars_.empty())
        note = "CARS.DAT lists no car whose files are in this folder.";
    else if (!FilePresent(dir, "TD2EGA.EXE"))
        note = "This folder needs TD2EGA.EXE.";
    else if (!haveProgram)
        note = wxString::Format("%s isn't there.", wxFileName(program).GetFullName());
    else {
        int stages = 0;
        for (const Scenery& s : sceneries_) stages += static_cast<int>(s.stages.size());
        note = wxString::Format("Found %d %s with %d stages and %d %s.", static_cast<int>(sceneries_.size()),
                                sceneries_.size() == 1 ? "scenery" : "sceneries", stages,
                                static_cast<int>(cars_.size()), cars_.size() == 1 ? "car" : "cars");
    }
    const bool ok = haveProgram && !sceneries_.empty() && !cars_.empty() && FilePresent(dir, "TD2EGA.EXE");
    statusIcon_->Show(!ok);
    statusNote_->SetLabel(note);
    // A long note takes two lines rather than widening the window.
    statusNote_->Wrap(FromDIP(PAGE_WIDTH - 80));

    const bool quick = quick_->GetValue(), opponent = race_->GetSelection() == 1;
    scenery_->Enable(quick && !sceneries_.empty());
    stage_->Enable(quick && scenery_->GetSelection() > 0);
    race_->Enable(quick);
    car_->Enable(!cars_.empty());
    opponent_->Enable(!opponents_.empty() && (!quick || opponent));

    const bool enhanced = !classic_->GetValue();
    for (wxWindow* w : std::initializer_list<wxWindow*>{resScale_, distance_, road_, sides_, mix_, valley_, detail_, position_})
        w->Enable(enhanced);

    play_->Enable(ok);
    play_->GetParent()->Layout();
    if (!loading_ && book_->GetSelection() == PAGE_MAIN) FitPage();
}

void LauncherFrame::BrowseFolder() {
    wxDirDialog dialog(this, "Choose the folder with the game's files", folder_->GetValue(),
                       wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
    if (dialog.ShowModal() == wxID_OK) folder_->SetValue(dialog.GetPath());  // raises wxEVT_TEXT
}

void LauncherFrame::BrowseProgram() {
    wxFileName current(program_->GetValue());
#ifdef __WXMSW__
    const char* const filter = "Programs (*.exe)|*.exe|All files (*.*)|*.*";
#else
    const char* const filter = "All files|*";
#endif
    wxFileDialog dialog(this, "Choose testdrive2-enhanced", current.GetPath(), current.GetFullName(), filter,
                        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialog.ShowModal() == wxID_OK) program_->SetValue(dialog.GetPath());  // raises wxEVT_TEXT
}

void LauncherFrame::Play() {
    Save();
    GameOptions options;
    options.program = wxFileName(program_->GetValue()).GetFullPath();
    options.gameDir = wxFileName(folder_->GetValue()).GetFullPath();
    if (quick_->GetValue()) {
        const int i = scenery_->GetSelection(), k = stage_->GetSelection();
        options.startStage = i > 0 && k >= 0 ? StageCode(sceneries_[i - 1], sceneries_[i - 1].stages[k])
                                             : wxString("default");
        options.againstOpponent = race_->GetSelection() == 1;
    }
    options.car = carCode_;
    options.opponent = opponentCode_;
    options.scale = scale_->GetSelection() + MIN_SCALE;
    options.resScale = resScale_->GetSelection() + MIN_RES;
    options.drawDistance = distance_->GetValue();
    options.simTicks = speed_->GetValue();
    options.enhancedRoad = road_->GetValue();
    options.enhancedSides = sides_->GetValue();
    options.mixCars = mix_->GetValue();
    options.valley = valley_->GetValue();
    options.detailMax = detail_->GetValue();
    options.showPosition = position_->GetValue();
    options.classic = classic_->GetValue();
    options.keys = keys::Argument(bindings_);
    wxString error;
    if (!LaunchGame(options, error)) wxMessageBox(error, APP_TITLE, wxOK | wxICON_ERROR, this);
}

void LauncherFrame::Save() {
    // A folder or program left at its default is stored empty, so it follows the launcher if it moves.
    const wxString dir = folder_->GetValue(), program = program_->GetValue();
    settings::SetString(SECTION, "GameFolder",
                        wxFileName(dir).SameAs(wxFileName(DefaultGameDir())) ? wxString() : dir);
    settings::SetString(SECTION, "Program",
                        wxFileName(program).SameAs(wxFileName(DefaultProgram())) ? wxString() : program);
    settings::SetInt(SECTION, "QuickStart", quick_->GetValue() ? 1 : 0);
    settings::SetString(SECTION, "Scenery", sceneryCode_);
    settings::SetInt(SECTION, "Stage", stageNumber_);
    settings::SetInt(SECTION, "AgainstOpponent", race_->GetSelection() == 1 ? 1 : 0);
    settings::SetString(SECTION, "Car", carCode_);
    settings::SetString(SECTION, "Opponent", opponentCode_);
    settings::SetInt(SECTION, "Scale", scale_->GetSelection() + MIN_SCALE);
    settings::SetInt(SECTION, "ResScale", resScale_->GetSelection() + MIN_RES);
    settings::SetInt(SECTION, "DrawDistance", distance_->GetValue());
    settings::SetInt(SECTION, "GameSpeed", speed_->GetValue());
    settings::SetInt(SECTION, "EnhancedRoad", road_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "EnhancedSides", sides_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "MixCars", mix_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "Valley", valley_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "DetailMax", detail_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "ShowPosition", position_->GetValue() ? 1 : 0);
    settings::SetInt(SECTION, "Classic", classic_->GetValue() ? 1 : 0);
    settings::SaveWindowPosition(SECTION, this);
}

void LauncherFrame::About() {
    const wxString title = wxString("About ") + APP_TITLE;
    const wxString heading = wxString(APP_TITLE) + " " + APP_VERSION_TEXT;
    const wxString blurb = "Starts Test Drive II: The Duel with the enhanced road view of Test Drive II Enhanced.";
#ifdef __WXMSW__
    // The Windows task dialog.
    const wxString content = wxString::Format(
        "%s\n\n"
        "Author: Krzysztof Kania\n"
        "Website: <a href=\"%s\">kkania.com</a>\n"
        "Support: <a href=\"%s\">buymeacoffee.com/krzysztofkania</a>",
        blurb, WEBSITE, SUPPORT);
    wxIcon icon;
    icon.CopyFromBitmap(AppBitmap(FromDIP(32)));
    TASKDIALOGCONFIG dialog{};
    dialog.cbSize = sizeof dialog;
    dialog.hwndParent = static_cast<HWND>(GetHWND());
    dialog.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_USE_HICON_MAIN | TDF_ALLOW_DIALOG_CANCELLATION |
                     TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.dwCommonButtons = TDCBF_OK_BUTTON;
    dialog.pszWindowTitle = title.wc_str();
    dialog.hMainIcon = static_cast<HICON>(icon.GetHICON());
    dialog.pszMainInstruction = heading.wc_str();
    dialog.pszContent = content.wc_str();
    dialog.pfCallback = AboutCallback;
    TaskDialogIndirect(&dialog, nullptr, nullptr, nullptr);
#else
    wxDialog dialog(this, wxID_ANY, title);
    auto* body = new wxBoxSizer(wxHORIZONTAL);
    body->Add(new wxStaticBitmap(&dialog, wxID_ANY, AppBitmap(dialog.FromDIP(48))), 0, wxALL, dialog.FromDIP(12));

    auto* text = new wxBoxSizer(wxVERTICAL);
    auto* headingText = new wxStaticText(&dialog, wxID_ANY, heading);
    headingText->SetFont(dialog.GetFont().Bold().Scaled(1.3f));
    text->Add(headingText, 0, wxBOTTOM, dialog.FromDIP(8));
    text->Add(new wxStaticText(&dialog, wxID_ANY, blurb), 0, wxBOTTOM, dialog.FromDIP(12));
    text->Add(new wxStaticText(&dialog, wxID_ANY, "Author: Krzysztof Kania"));
    AddLink(&dialog, text, "Website:", "kkania.com", WEBSITE);
    AddLink(&dialog, text, "Support:", "buymeacoffee.com/krzysztofkania", SUPPORT);
    body->Add(text, 1, wxTOP | wxRIGHT | wxBOTTOM, dialog.FromDIP(12));

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(body, 1, wxEXPAND);
    all->Add(dialog.CreateStdDialogButtonSizer(wxOK), 0, wxEXPAND | wxALL, dialog.FromDIP(8));
    dialog.SetSizerAndFit(all);
    dialog.CentreOnParent();
    dialog.ShowModal();
#endif
}
