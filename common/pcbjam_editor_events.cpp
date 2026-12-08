// pcbjam WASM addition — see pcbjam_editor_events.h.

#include <pcbjam_editor_events.h>
#include <pcbjam_read_only.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <typeinfo>

#include <wx/event.h>
#include <wx/eventfilter.h>
#include <wx/hyperlink.h>
#include <wx/string.h>
#include <wx/window.h>

#if defined( __EMSCRIPTEN__ ) || defined( __GNUG__ )
#include <cxxabi.h> // DynamicClassName() demangles on every such compiler, native ones too
#endif

#if defined( __EMSCRIPTEN__ )
#include <emscripten.h>
#endif

namespace PCBJAM_EDITOR_EVENTS
{

void NotifyAction( const std::string& aName, int aDepth )
{
#if defined( __EMSCRIPTEN__ )
    // try/catch: a throwing page listener must never reach the wasm stack
    // (under JSPI it would reject the suspended coroutine).
    EM_ASM(
            {
                try
                {
                    window.dispatchEvent( new CustomEvent( 'pcbjam:editor-event', {
                        detail : { type : 'action', name : UTF8ToString( $0 ), depth : $1 }
                    } ) );
                }
                catch( e )
                {
                    console.error( 'pcbjam:editor-event action', e );
                }
            },
            aName.c_str(), aDepth );
#else
    (void) aName;
    (void) aDepth;
#endif
}


void NotifyDialog( bool aShown, const wxWindow* aWindow, const std::string& aClassName,
                   const wxString& aTitle, bool aModal )
{
#if defined( __EMSCRIPTEN__ )
    // The pointer as a decimal string: the same id wxElementRegistry uses.
    uintptr_t ptr = reinterpret_cast<uintptr_t>( aWindow );

    EM_ASM(
            {
                try
                {
                    window.dispatchEvent( new CustomEvent( 'pcbjam:editor-event', {
                        detail : {
                            type : $0 ? 'dialogShown' : 'dialogClosed',
                            cls : UTF8ToString( $1 ),
                            ptr : $2.toString(),
                            title : UTF8ToString( $3 ),
                            modal : !!$4
                        }
                    } ) );
                }
                catch( e )
                {
                    console.error( 'pcbjam:editor-event dialog', e );
                }
            },
            aShown ? 1 : 0, aClassName.c_str(), ptr, aTitle.utf8_str().data(), aModal ? 1 : 0 );
#else
    (void) aShown;
    (void) aWindow;
    (void) aClassName;
    (void) aTitle;
    (void) aModal;
#endif
}


void NotifySimulation( bool aFinished, const std::string& aKind, bool aOk, int aPoints,
                       const wxString& aTraces )
{
#if defined( __EMSCRIPTEN__ )
    EM_ASM(
            {
                try
                {
                    window.dispatchEvent( new CustomEvent( 'pcbjam:editor-event', {
                        detail : {
                            type : $0 ? 'simFinished' : 'simPlotChanged',
                            kind : UTF8ToString( $1 ),
                            ok : !!$2,
                            points : $3,
                            traces : UTF8ToString( $4 ).split( '\n' ).filter( function( t ) { return t.length > 0; } )
                        }
                    } ) );
                }
                catch( e )
                {
                    console.error( 'pcbjam:editor-event simulation', e );
                }
            },
            aFinished ? 1 : 0, aKind.c_str(), aOk ? 1 : 0, aPoints, aTraces.utf8_str().data() );
#else
    (void) aFinished;
    (void) aKind;
    (void) aOk;
    (void) aPoints;
    (void) aTraces;
#endif
}


void NotifyCheckFinished( const std::string& aKind, int aErrors, int aWarnings, int aUnconnected )
{
#if defined( __EMSCRIPTEN__ )
    EM_ASM(
            {
                try
                {
                    window.dispatchEvent( new CustomEvent( 'pcbjam:editor-event', {
                        detail : {
                            type : 'checkFinished',
                            kind : UTF8ToString( $0 ),
                            errors : $1,
                            warnings : $2,
                            unconnected : $3
                        }
                    } ) );
                }
                catch( e )
                {
                    console.error( 'pcbjam:editor-event check', e );
                }
            },
            aKind.c_str(), aErrors, aWarnings, aUnconnected );
#else
    (void) aKind;
    (void) aErrors;
    (void) aWarnings;
    (void) aUnconnected;
#endif
}


// fork-on-edit: see the header. The UI runs on one thread, so plain statics do.
static const char* s_askedBy = nullptr;
static KEY_PRESS*  s_keyPress = nullptr;


ASKED_BY::ASKED_BY( const char* aSource ) :
        m_previous( s_askedBy )
{
    s_askedBy = aSource;
}


ASKED_BY::~ASKED_BY()
{
    s_askedBy = m_previous;
}


const char* TakeAskedBy()
{
    const char* source = s_askedBy;
    s_askedBy = nullptr;
    return source;
}


static void notifyBlocked( const std::string& aName, const char* aSource, bool aHasSelection )
{
#if defined( __EMSCRIPTEN__ )
    EM_ASM(
            {
                try
                {
                    window.dispatchEvent( new CustomEvent( 'pcbjam:editor-event', {
                        detail : {
                            type : 'blocked',
                            name : UTF8ToString( $0 ),
                            source : UTF8ToString( $1 ),
                            hasSelection : !!$2
                        }
                    } ) );
                }
                catch( e )
                {
                    console.error( 'pcbjam:editor-event blocked', e );
                }
            },
            aName.c_str(), aSource, aHasSelection ? 1 : 0 );
#else
    (void) aName;
    (void) aSource;
    (void) aHasSelection;
#endif
}


KEY_PRESS::KEY_PRESS( bool aIsKeyPress ) :
        m_active( aIsKeyPress ),
        m_previous( s_keyPress )
{
    if( m_active )
        s_keyPress = this;
}


KEY_PRESS::~KEY_PRESS()
{
    leave();
}


void KEY_PRESS::leave()
{
    if( m_active )
    {
        s_keyPress = m_previous;
        m_active = false;
    }
}


void KEY_PRESS::Blocked( const std::string& aName, bool aHasSelection )
{
    m_blocked.emplace_back( aName, aHasSelection );
}


void KEY_PRESS::Settle( bool aHandled )
{
    const bool report = m_active && !aHandled;

    // Left before the report: whatever the tools do with the key afterwards is not this press.
    leave();

    if( report )
    {
        for( const auto& [name, hasSelection] : m_blocked )
            notifyBlocked( name, "hotkey", hasSelection );
    }

    m_blocked.clear();
}


void ActionBlocked( const std::string& aName, const char* aAskedBy, bool aHasSelection )
{
    if( aAskedBy && s_keyPress && std::strcmp( aAskedBy, "hotkey" ) == 0 )
    {
        s_keyPress->Blocked( aName, aHasSelection );
        return;
    }

    notifyBlocked( aName, aAskedBy ? aAskedBy : "none", aHasSelection );
}


bool BlockedLink( const std::string& aName )
{
    if( !PCBJAM_READ_ONLY::IsReadOnly() || PCBJAM_READ_ONLY::IsActionAllowed( aName ) )
        return false;

    notifyBlocked( aName, "menu", false );
    return true;
}


#if defined( __EMSCRIPTEN__ )
// fork-on-edit: the links BlockedLink() is for. Each one is the only link placed directly on
// its dialog, and its handler runs `action` and then goes on whatever came of it.
static const struct
{
    const char* dialog; ///< the class of the top-level window the link sits on
    const char* action; ///< what the link's handler runs
} s_lockedLinks[] = {
    { "DIALOG_FIND", "common.Interactive.search" },     // pcbnew/dialogs/dialog_find.cpp
    { "DIALOG_SCH_FIND", "common.Interactive.search" }, // eeschema/dialogs/dialog_sch_find.cpp
};


/// wx shows every event to the registered filters once, before any handler. A click on a link
/// arrives as wxEVT_HYPERLINK with the link as its object (wxHyperlinkCtrlBase::SendEvent).
class LOCKED_LINK_FILTER : public wxEventFilter
{
public:
    int FilterEvent( wxEvent& aEvent ) override
    {
        if( aEvent.GetEventType() != wxEVT_HYPERLINK )
            return Event_Skip;

        wxHyperlinkCtrl* link = dynamic_cast<wxHyperlinkCtrl*>( aEvent.GetEventObject() );
        wxWindow*        dialog = link ? link->GetParent() : nullptr;

        if( !dialog || !dialog->IsTopLevel() || !link->IsShown() )
            return Event_Skip;

        const std::string cls = DynamicClassName( typeid( *dialog ) );

        for( const auto& known : s_lockedLinks )
        {
            // Event_Processed: the dialog's handler does not run, and wx does not take the link
            // for an unhandled one (it opens those in a browser). Never Event_Ignore here, which
            // means just that. A session that is not locked is not touched: Event_Skip.
            if( cls == known.dialog && BlockedLink( known.action ) )
                return Event_Processed;
        }

        return Event_Skip;
    }
};
#endif


void WatchLockedLinks()
{
#if defined( __EMSCRIPTEN__ )
    static LOCKED_LINK_FILTER* s_filter = nullptr;

    if( !s_filter )
    {
        // Lives as long as the page: never removed, never freed.
        s_filter = new LOCKED_LINK_FILTER();
        wxEvtHandler::AddFilter( s_filter );
    }
#endif
}


std::string DynamicClassName( const std::type_info& aType )
{
    std::string name = aType.name();

#if defined( __EMSCRIPTEN__ ) || defined( __GNUG__ )
    int   status = 0;
    char* demangled = abi::__cxa_demangle( aType.name(), nullptr, nullptr, &status );

    if( status == 0 && demangled )
        name = demangled;

    std::free( demangled );
#endif

    // Drop any namespace / template noise: "ns::DIALOG_FOO" → "DIALOG_FOO".
    size_t colon = name.rfind( "::" );

    if( colon != std::string::npos )
        name = name.substr( colon + 2 );

    return name;
}

} // namespace PCBJAM_EDITOR_EVENTS
