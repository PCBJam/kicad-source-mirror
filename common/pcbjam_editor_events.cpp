// pcbjam WASM addition — see pcbjam_editor_events.h.

#include <pcbjam_editor_events.h>
#include <pcbjam_read_only.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <typeinfo>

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
