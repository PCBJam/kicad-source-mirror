// pcbjam addition - see pcbjam_tool_dispatch.h.

#include <pcbjam_tool_dispatch.h>

#include <wx/window.h> // tools_holder.h names wxWindow without declaring it

#include <pcbjam_read_only.h>
#include <tool/selection.h>
#include <tool/tool_event.h>
#include <tool/tool_manager.h>
#include <tool/tools_holder.h>

#ifdef __EMSCRIPTEN__
// How deep the processEvent calls that passed the gate are nested right now. One count for
// every tool manager of the image; the UI runs on one thread.
static int s_eventDepth = 0;


PCBJAM_TOOL_DISPATCH::DEPTH::DEPTH()
{
    ++s_eventDepth;
}


PCBJAM_TOOL_DISPATCH::DEPTH::~DEPTH()
{
    --s_eventDepth;
}
#endif


PCBJAM_TOOL_DISPATCH::PCBJAM_TOOL_DISPATCH( TOOL_MANAGER& aManager, const TOOL_EVENT& aEvent,
                                            const std::string& aCommand )
{
    const bool isAction = aEvent.Category() == TC_COMMAND
                          && ( aEvent.Action() == TA_ACTION || aEvent.Action() == TA_ACTIVATE
                               || aEvent.Action() == TA_REACTIVATE );

#ifdef __EMSCRIPTEN__
    // Taken by every action event, also by one that passes the gate or has no name: a mark
    // left standing would stick to whatever that action issues itself.
    const char* askedBy = isAction ? PCBJAM_EDITOR_EVENTS::TakeAskedBy() : nullptr;
#endif

    if( isAction && PCBJAM_READ_ONLY::IsReadOnly() && !PCBJAM_READ_ONLY::IsActionAllowed( aCommand ) )
    {
#ifdef __EMSCRIPTEN__
        // Tell the page what was swallowed and who asked for it. The selection tool is looked
        // up by name first: KiCad issues actions before the tools are registered, and the
        // frame's accessor needs the tool.
        PCBJAM_EDITOR_EVENTS::ActionBlocked(
                aCommand, askedBy,
                aManager.FindTool( "common.InteractiveSelection" ) && aManager.GetToolHolder()
                        && !aManager.GetToolHolder()->GetCurrentSelection().Empty() );
#endif

        // Not counted in the depth, not reported as an action, no key press scope.
        m_swallowed = true;
        return;
    }

#ifdef __EMSCRIPTEN__
    m_depth.emplace();

    // TA_REACTIVATE and events without a name are not reported.
    if( aEvent.Category() == TC_COMMAND
            && ( aEvent.Action() == TA_ACTION || aEvent.Action() == TA_ACTIVATE )
            && !aCommand.empty() )
    {
        PCBJAM_EDITOR_EVENTS::NotifyAction( aCommand, s_eventDepth - 1 );
    }

    // Last: the scope is for what DispatchHotKey() tries, which comes next in processEvent.
    m_keyPress.emplace( aEvent.Action() == TA_KEY_PRESSED );
#else
    (void) aManager;
#endif
}


// The members do the work: the key press scope ends (a no-op once it is settled), then the depth.
PCBJAM_TOOL_DISPATCH::~PCBJAM_TOOL_DISPATCH() = default;


void PCBJAM_TOOL_DISPATCH::SettleHotKey( bool aHandled )
{
#ifdef __EMSCRIPTEN__
    if( m_keyPress )
        m_keyPress->Settle( aHandled );
#else
    (void) aHandled;
#endif
}
