/*
 * pcbjam addition: everything pcbjam does with an event in TOOL_MANAGER::processEvent, kept
 * out of KiCad's own file. tool_manager.cpp makes one PCBJAM_TOOL_DISPATCH per call, right
 * before KiCad's hotkey dispatch, and asks it two things.
 *
 * What the object does, in this order:
 *
 *  1. The read-only gate (read-only-viewer). Every action execution funnels through
 *     processEvent: hotkeys re-enter as TA_ACTION via DispatchHotKey/RunHotKey, menus dispatch
 *     through ACTION_MENU::OnMenuEvent -> ProcessEvent, and direct RunAction calls (e.g. the
 *     selection tools' drag-to-move) land there via doRunAction. In read-only mode everything
 *     but the view-only allowlist (pcbjam_read_only.cpp) is swallowed; raw key/mouse events
 *     (non-TC_COMMAND) pass through untouched.
 *
 *  2. Who asked (fork-on-edit, project-page 0006). A toolbar click, a menu choice and each
 *     action a key press tries leave a mark (PCBJAM_EDITOR_EVENTS::ASKED_BY). It belongs to
 *     the first action event after it, whether that one runs or not, so every action event
 *     takes it here. A swallowed action is reported to the page with it.
 *
 *  3. The action report (overlay-system). Every action that passes the gate is reported to
 *     the page, with the processEvent nesting depth, so that the page can tell user input (0)
 *     from actions a running tool issued.
 *
 *  4. The key press scope (fork-on-edit). A key press can try several actions; what the gate
 *     swallowed of them is reported once, and only if none of them ran
 *     (PCBJAM_EDITOR_EVENTS::KEY_PRESS).
 *
 * Steps 2 to 4 exist in the wasm build only. A native build keeps the gate, which never
 * closes there: nothing calls PCBJAM_READ_ONLY::Set().
 */

#ifndef PCBJAM_TOOL_DISPATCH_H
#define PCBJAM_TOOL_DISPATCH_H

#include <optional>
#include <string>

#ifdef __EMSCRIPTEN__
#include <pcbjam_editor_events.h>
#endif

class TOOL_EVENT;
class TOOL_MANAGER;

class PCBJAM_TOOL_DISPATCH
{
public:
    /**
     * @param aCommand the event's command name. TOOL_EVENT keeps it private and TOOL_MANAGER
     *                 is its friend, so the caller reads it.
     */
    PCBJAM_TOOL_DISPATCH( TOOL_MANAGER& aManager, const TOOL_EVENT& aEvent,
                          const std::string& aCommand );
    ~PCBJAM_TOOL_DISPATCH();

    PCBJAM_TOOL_DISPATCH( const PCBJAM_TOOL_DISPATCH& ) = delete;
    PCBJAM_TOOL_DISPATCH& operator=( const PCBJAM_TOOL_DISPATCH& ) = delete;

    /** The read-only gate swallowed the event: processEvent answers false and does no more. */
    bool Swallows() const { return m_swallowed; }

    /** Right after DispatchHotKey(), before the tools get the event: `aHandled` is its answer. */
    void SettleHotKey( bool aHandled );

private:
    bool m_swallowed = false;

#ifdef __EMSCRIPTEN__
    /// Counts one processEvent call in the nesting depth for as long as it lives.
    struct DEPTH
    {
        DEPTH();
        ~DEPTH();

        DEPTH( const DEPTH& ) = delete;
        DEPTH& operator=( const DEPTH& ) = delete;
    };

    // Members end in reverse order: the key press scope first, then the depth. And as members
    // they also end when the constructor is left by an exception, like the two locals that
    // processEvent had before.
    std::optional<DEPTH>                           m_depth;
    std::optional<PCBJAM_EDITOR_EVENTS::KEY_PRESS> m_keyPress;
#endif
};

#endif // PCBJAM_TOOL_DISPATCH_H
