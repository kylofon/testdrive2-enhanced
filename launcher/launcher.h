// launcher.h -- the launcher window: choose the game folder and the program,
// then Play. The Game settings menu shows a page in the window in place of
// the main one: Start (the intro and menus, or a race at once on a chosen
// stage and car), Options (the game's speed, the position, Classic), Graphics
// (the window and the enhanced road view) and Key bindings.
#pragma once

#include <wx/frame.h>

#include <vector>

#include "game.h"
#include "keys.h"

class wxButton;
class wxCheckBox;
class wxChoice;
class wxSimplebook;
class wxSizer;
class wxSpinCtrl;
class wxStaticBitmap;
class wxStaticText;
class wxTextCtrl;

extern const char* const APP_TITLE;

class LauncherFrame : public wxFrame {
public:
    LauncherFrame();

private:
    wxWindow* CreateMainPage(wxWindow* parent);
    wxWindow* CreateStartPage(wxWindow* parent);
    wxWindow* CreateOptionsPage(wxWindow* parent);
    wxWindow* CreateGraphicsPage(wxWindow* parent);
    wxWindow* CreateKeysPage(wxWindow* parent);
    // Apply and Cancel for the bottom of a settings page.
    wxSizer* PageButtons(wxWindow* page);
    void CreateMenus();
#ifdef __WXMSW__
    WXLRESULT MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam) override;
#endif
    void FitPage();
    // A settings page (PAGE_*) in place of the main one, and back: Apply keeps and saves its
    // changes, Cancel puts back the values it had when opened.
    void OpenPage(int page);
    void ClosePage(bool apply);
    void Preferences();
    void SetTopmost(bool on);
    // Key bindings: a new key for action i, the buttons from edited_.
    void ChangeKey(int action);
    void ShowEditedKeys();

    // Reads the folder's sceneries and cars again and refills their lists,
    // keeping the chosen ones where they still exist.
    void Reload();
    void FillStages();
    void FillCars();
    // Checks the folder and the program and enables Play and the controls to match.
    void UpdateState();
    void BrowseFolder();
    void BrowseProgram();
    void Play();
    void About();
    void Save();

    wxTextCtrl* folder_ = nullptr;
    wxTextCtrl* program_ = nullptr;
    wxStaticBitmap* statusIcon_ = nullptr;
    wxStaticText* statusNote_ = nullptr;
    wxCheckBox* quick_ = nullptr;
    wxChoice* scenery_ = nullptr;  // "Default", then the sceneries
    wxChoice* stage_ = nullptr;
    wxChoice* race_ = nullptr;     // the clock / the opponent
    wxChoice* car_ = nullptr;      // "Default", then the cars
    wxChoice* opponent_ = nullptr; // "Default", then the cars that can be raced against
    wxChoice* scale_ = nullptr;
    wxChoice* resScale_ = nullptr;
    wxSpinCtrl* distance_ = nullptr;
    wxSpinCtrl* speed_ = nullptr;     // --sim-ticks
    wxCheckBox* road_ = nullptr;
    wxCheckBox* sides_ = nullptr;
    wxCheckBox* mix_ = nullptr;
    wxCheckBox* valley_ = nullptr;
    wxCheckBox* detail_ = nullptr;
    wxCheckBox* position_ = nullptr;
    wxCheckBox* classic_ = nullptr;
    wxButton* play_ = nullptr;

    // The Key bindings page: one button per action.
    std::vector<wxButton*> keyButtons_;
    keys::Bindings bindings_;  // saved
    keys::Bindings edited_;    // on the Key bindings page

    // The values when a page was opened, for Cancel: the Options or Graphics page's controls in order,
    // the Start page's choices.
    std::vector<int> optionValues_;
    struct StartChoices {
        bool quick = false;
        int race = 0;
        wxString scenery, car, opponent;
        int stage = 0;
    } startSaved_;

    std::vector<Scenery> sceneries_;
    std::vector<Car> cars_;
    std::vector<Car> opponents_;
    // The choices, kept while the lists are refilled; empty codes are "Default".
    wxString sceneryCode_;
    int stageNumber_ = 0;
    wxString carCode_;
    wxString opponentCode_;
    wxSimplebook* book_ = nullptr;
    bool topmost_ = false;
    bool loading_ = true;  // no edits are recorded while the window is built
};
