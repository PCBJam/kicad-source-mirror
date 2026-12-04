/*
 * pcbjam WASM addition: editor events for the page (overlay-system 0002 M2).
 *
 * The guide overlay needs to know what the user DID — "the Place Symbols
 * tool was activated", "the symbol chooser opened" — to advance a tutorial.
 * These hooks turn two funnels into `pcbjam:editor-event` CustomEvents on
 * `window`:
 *
 *   - TOOL_MANAGER::processEvent: every action (toolbar, hotkey, menu,
 *     RunAction) passes through as a TC_COMMAND event with its name.
 *   - DIALOG_SHIM::Show: every KiCad dialog shows and hides through it (the
 *     wasm port's ShowModal/EndModal call Show virtually).
 *
 * window CustomEvents rather than a window.kicadCollab slot: those have one
 * handler per key; any number of page listeners can subscribe here.
 * Native builds compile these as no-ops.
 */

#ifndef PCBJAM_EDITOR_EVENTS_H
#define PCBJAM_EDITOR_EVENTS_H

#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

#include <kicommon.h>

class wxWindow;
class wxString;

#ifdef __EMSCRIPTEN__
/// fork-on-edit: implemented by the wasm bindings (kicad_editor_embind.cpp). Weak, so a build
/// without the bindings links and does nothing, like pcbjam_progress_may_yield().
extern "C" void pcbjam_toolbars_recreated( wxWindow* aFrame ) __attribute__(( weak ));
#endif

namespace PCBJAM_EDITOR_EVENTS
{

/** An action ran (TC_COMMAND TA_ACTION/TA_ACTIVATE). `aDepth` is the
 *  processEvent nesting: 0 for user input, > 0 for actions a running tool
 *  issued itself. */
KICOMMON_API void NotifyAction( const std::string& aName, int aDepth );

/** A KiCad dialog was shown or hidden. `aWindow` is the dialog as a wxWindow
 *  (its pointer is the window's id in wxElementRegistry). `aModal`: it runs a nested
 *  event loop (ShowModal, ShowQuasiModal, a modal frame) — the page must not read the
 *  engine while it is open; a modeless dialog (ERC, DRC, Find) leaves the editor as is. */
KICOMMON_API void NotifyDialog( bool aShown, const wxWindow* aWindow,
                                const std::string& aClassName, const wxString& aTitle,
                                bool aModal = true );

/** An electrical or design rules check finished in its dialog (`aKind` "erc" or "drc"):
 *  the error and warning counts the dialog shows, and the unconnected items (DRC).
 *  "Run ERC" / "Run DRC" are dialog buttons, not tool actions, so without this the page
 *  cannot tell that a check ran, let alone that it came back clean (overlay-system 0005). */
KICOMMON_API void NotifyCheckFinished( const std::string& aKind, int aErrors, int aWarnings,
                                       int aUnconnected );

/** KiCad's simulator finished a run (`aFinished`) or changed what its plot shows (a probe click,
 *  the signals list): the analysis kind in lower case ("tran", "ac", "op"…), whether the run
 *  produced data, the point count, and the names of the plotted traces ("I(D1)", "V(/Q1C)")
 *  separated by newlines. Without it the page cannot tell that a simulation ran or what it
 *  shows (overlay-system 0006). */
KICOMMON_API void NotifySimulation( bool aFinished, const std::string& aKind, bool aOk, int aPoints,
                                    const wxString& aTraces );

/**
 * fork-on-edit (project-page 0006): who asked for an action that the read-only gate swallowed.
 *
 * The gate (TOOL_MANAGER::processEvent) cannot tell the visitor's click from an action KiCad
 * issues by itself (pluginsReload at startup, refreshPreview after an arrow key). So the places
 * that turn the visitor's own input into an action open an ASKED_BY scope right before they
 * dispatch it: a toolbar click, a chosen menu item, and each action a key press tries. The gate
 * takes the mark with the first action event that reaches it. Whatever that action issues itself
 * finds none, and the mark is gone when the scope ends, so it cannot stick to a later action.
 */
class KICOMMON_API ASKED_BY
{
public:
    /** @param aSource "toolbar", "menu" or "hotkey" (a string literal); nullptr marks nothing. */
    explicit ASKED_BY( const char* aSource );
    ~ASKED_BY();

    ASKED_BY( const ASKED_BY& ) = delete;
    ASKED_BY& operator=( const ASKED_BY& ) = delete;

private:
    const char* m_previous;
};

/** The mark of the open ASKED_BY scope, taken once: the next call answers nullptr. */
KICOMMON_API const char* TakeAskedBy();

/**
 * One key press, around TOOL_MANAGER's DispatchHotKey call. A key can be bound to several actions:
 * ACTION_MANAGER::RunHotKey tries the next one when an action answers false, and a blocked action
 * answers false. What was blocked is therefore collected and settled once per key press.
 *
 * Every blocked action of the key press is reported, not only the first. The editor binary holds
 * both editors, and a key tries the other editor's action too: in the PCB editor "X" tries the
 * schematic's "mirror" before "route a track", and "J" tries only the schematic's "place
 * junction". The page tells the two apart by the names (proof 1 of project-page 0006).
 */
class KICOMMON_API KEY_PRESS
{
public:
    explicit KEY_PRESS( bool aIsKeyPress );
    ~KEY_PRESS();

    KEY_PRESS( const KEY_PRESS& ) = delete;
    KEY_PRESS& operator=( const KEY_PRESS& ) = delete;

    /** The key press is dispatched: a report per blocked action, unless an action it tried ran. */
    void Settle( bool aHandled );

    /** For ActionBlocked: an action this key press tried was blocked. */
    void Blocked( const std::string& aName, bool aHasSelection );

private:
    void leave();

    bool                                       m_active;
    KEY_PRESS*                                 m_previous;
    std::vector<std::pair<std::string, bool>> m_blocked; ///< name, "something is selected"
};

/** The read-only gate swallowed the action `aName`. `aAskedBy` is what TakeAskedBy() answered for
 *  its event; nullptr means nobody asked: KiCad itself, or a drag or double-click that a selection
 *  tool turned into an action. Sends { type: "blocked", name, source, hasSelection } with source
 *  "toolbar", "menu", "hotkey" or "none". A blocked hotkey is held back until its key press is
 *  settled (KEY_PRESS). */
KICOMMON_API void ActionBlocked( const std::string& aName, const char* aAskedBy, bool aHasSelection );

/** For a link or button of a dialog that runs an action itself and then goes on as if it had run
 *  (Find's "Show search panel" closes Find and moves the keyboard to the panel). When the read-only
 *  gate would swallow `aName`, this reports it like a blocked menu item and answers true: the
 *  click is then not passed on, and the dialog stays as it is. False in a session that is not
 *  locked. */
KICOMMON_API bool BlockedLink( const std::string& aName );

/** Answer such links in a locked session, with no edit in the dialogs' own (upstream) files: a wx
 *  event filter sees the click before the dialog's handler, and takes it when BlockedLink() says
 *  so. The links it knows are listed in pcbjam_editor_events.cpp. Installed once, by the first
 *  PCBJAM_READ_ONLY::Set( true ); does nothing in a native build. */
KICOMMON_API void WatchLockedLinks();

/** A frame rebuilt its toolbars (EDA_BASE_FRAME::RecreateToolbars): they are back in KiCad's
 *  default state. Called before control returns to the browser. */
inline void ToolbarsRecreated( wxWindow* aFrame )
{
#ifdef __EMSCRIPTEN__
    if( pcbjam_toolbars_recreated )
        pcbjam_toolbars_recreated( aFrame );
#else
    (void) aFrame;
#endif
}

/** The unqualified, demangled class name of a polymorphic object's dynamic
 *  type, e.g. "DIALOG_SYMBOL_CHOOSER". */
KICOMMON_API std::string DynamicClassName( const std::type_info& aType );

} // namespace PCBJAM_EDITOR_EVENTS

#endif // PCBJAM_EDITOR_EVENTS_H
