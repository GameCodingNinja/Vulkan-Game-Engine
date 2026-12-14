
//
//  FILE:  scripteasing.cpp
//  DESC:  CEasing and easing curve AngelScript registration. Scripts pick
//         a curve by the NEasing::EEasing enum, mapped to the curve's
//         function through a table indexed by the enum.
//

// Physical component dependency
#include <script/scripteasing.h>

// Game lib dependencies
#include <utilities/easing.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

// Standard lib dependencies
#include <new>
#include <iterator>

namespace NScriptEasing
{
    struct SCurve
    {
        const char * pName;
        EasingFunc func;
    };

    // In NEasing::EEasing order; the enum value is the index
    constexpr SCurve CURVES[] = {
        { "linear", NEasing::linear },
        { "inQuad", NEasing::inQuad },             { "outQuad", NEasing::outQuad },             { "inOutQuad", NEasing::inOutQuad },
        { "inCubic", NEasing::inCubic },           { "outCubic", NEasing::outCubic },           { "inOutCubic", NEasing::inOutCubic },
        { "inQuart", NEasing::inQuart },           { "outQuart", NEasing::outQuart },           { "inOutQuart", NEasing::inOutQuart },
        { "inSine", NEasing::inSine },             { "outSine", NEasing::outSine },             { "inOutSine", NEasing::inOutSine },
        { "inCirc", NEasing::inCirc },             { "outCirc", NEasing::outCirc },             { "inOutCirc", NEasing::inOutCirc },
        { "inBack", NEasing::inBack },             { "outBack", NEasing::outBack },             { "inOutBack", NEasing::inOutBack },
        { "inBounce", NEasing::inBounce },         { "outBounce", NEasing::outBounce },         { "inOutBounce", NEasing::inOutBounce },
        { "inElastic", NEasing::inElastic },       { "outElastic", NEasing::outElastic },       { "inOutElastic", NEasing::inOutElastic },
        { "inPow", NEasing::inPow },               { "outPow", NEasing::outPow },               { "inOutPow", NEasing::inOutPow } };

    //
    //  DESC: Get the curve for an enum value. Throws if it's out of range, or
    //        if an elastic curve's period (b) or a pow curve's power (a) isn't
    //        above 0, since those give NaN or a jump to the end.
    //
    EasingFunc GetCurve( asUINT type, float a, float b )
    {
        if( type >= std::size(CURVES) )
        {
            throw NExcept::CCriticalException( "Script Easing Error!",
                NGenFunc::FormatString( "Easing type %u is out of range.\n\n%s\nLine: %d",
                    type, __FUNCTION__, __LINE__ ) );
        }

        const EasingFunc func = CURVES[type].func;
        const bool elastic = (func == NEasing::inElastic) || (func == NEasing::outElastic) || (func == NEasing::inOutElastic);
        const bool pow = (func == NEasing::inPow) || (func == NEasing::outPow) || (func == NEasing::inOutPow);

        if( (elastic && !(b > 0.f)) || (pow && !(a > 0.f)) )
        {
            throw NExcept::CCriticalException( "Script Easing Error!",
                NGenFunc::FormatString( "Easing %s needs its %s above 0, not %g.\n\n%s\nLine: %d",
                    CURVES[type].pName, (elastic ? "period (b)" : "power (a)"), (elastic ? b : a), __FUNCTION__, __LINE__ ) );
        }

        return func;
    }

    //
    //  DESC: Constructor
    //
    void Constructor( void * pThisPointer )
    {
        new(pThisPointer) CEasing();
    }

    //
    //  DESC: Destructor
    //
    void Destructor( void * pThisPointer )
    {
        static_cast<CEasing *>(pThisPointer)->~CEasing();
    }

    //
    //  DESC: Init for use
    //  NOTE: Generic call; it takes more than the autowrapper's four arguments
    //
    void Init( asIScriptGeneric * pScriptGen )
    {
        CEasing * pEasing = static_cast<CEasing *>(pScriptGen->GetObject());
        const float start = pScriptGen->GetArgFloat(0);
        const float end = pScriptGen->GetArgFloat(1);
        const float seconds = pScriptGen->GetArgFloat(2);
        const float a = pScriptGen->GetArgFloat(4);
        const float b = pScriptGen->GetArgFloat(5);
        const EasingFunc func = GetCurve( pScriptGen->GetArgDWord(3), a, b );
        const bool resetCurrent = pScriptGen->GetArgByte(6) != 0;

        pEasing->init( start, end, seconds, func, a, b, resetCurrent );
    }

    //
    //  DESC: Ease a time with a curve, for scripts that drive their own time
    //
    float Ease( asUINT type, float t, float a, float b )
    {
        return GetCurve( type, a, b )( t, a, b );
    }

    //
    //  DESC: Register the class with AngelScript
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register the curve enum and the global ease function
        Throw( pEngine->SetDefaultNamespace("NEasing") );
        Throw( pEngine->RegisterEnum("EEasing") );
        for( asUINT i = 0; i < std::size(CURVES); ++i )
            Throw( pEngine->RegisterEnumValue("EEasing", CURVES[i].pName, i) );

        Throw( pEngine->RegisterGlobalFunction("float ease(EEasing, float, float a = 0, float b = 0)", WRAP_FN(Ease), asCALL_GENERIC) );
        Throw( pEngine->SetDefaultNamespace("") );

        // Register type
        Throw( pEngine->RegisterObjectType("CEasing", sizeof(CEasing), asOBJ_VALUE | asGetTypeTraits<CEasing>()) );

        Throw( pEngine->RegisterObjectBehaviour("CEasing", asBEHAVE_CONSTRUCT, "void f()", WRAP_OBJ_LAST(Constructor), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectBehaviour("CEasing", asBEHAVE_DESTRUCT,  "void f()", WRAP_OBJ_LAST(Destructor),  asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CEasing", "void init(float, float, float, NEasing::EEasing, float a = 0, float b = 0, bool resetCurrent = false)", asFUNCTION(Init), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CEasing", "void execute()",                         WRAP_MFN(CEasing, execute),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CEasing", "float getValue() const",                 WRAP_MFN(CEasing, getValue),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CEasing", "void finish()",                          WRAP_MFN(CEasing, finish),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CEasing", "void clear(bool clearFunc = false)",     WRAP_MFN(CEasing, clear),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CEasing", "bool isFinished() const",                WRAP_MFN(CEasing, isFinished),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CEasing", "bool isInitialized() const",             WRAP_MFN(CEasing, isInitialized), asCALL_GENERIC) );
    }
}
