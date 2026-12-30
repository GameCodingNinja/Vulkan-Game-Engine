
//
//  FILE:  scriptuicontrol.cpp
//  DESC:  CUIControl AngelScript registration as uiControl, with the
//         Vulkan engine's names. Calls for one control type throw on
//         another type, which becomes a script exception. Calls that
//         can find no control return a handle (uiControl@) that may be null.
//         Handles are counted proxies: one kept after its control is
//         freed throws when used.
//

// Physical component dependency
#include <script/scriptuicontrol.h>

// Game lib dependencies
#include <gui/uicontrol.h>
#include <gui/uibuttonlist.h>
#include <gui/uicheckbox.h>
#include <gui/uislider.h>
#include <gui/uiprogressbar.h>
#include <gui/uiscrollbox.h>
#include <gui/uimeter.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptobject.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptUIControl
{
    //
    //  DESC: Get the control as a type. Throws if it's another type.
    //
    template<typename T>
    T & as( CUIControl & control, EControlType type, const char * pTypeName )
    {
        if( control.getType() != type )
        {
            throw NExcept::CCriticalException( "Script Control Error!",
                NGenFunc::FormatString( "Control \"%s\" isn't a %s.\n\n%s\nLine: %d",
                    control.getName(), pTypeName, __FUNCTION__, __LINE__ ) );
        }

        return static_cast<T &>(control);
    }

    CUIButtonList & asButtonList( CUIControl & control ) { return as<CUIButtonList>( control, EControlType::BUTTON_LIST, "button list" ); }
    CUICheckBox & asCheckBox( CUIControl & control )     { return as<CUICheckBox>( control, EControlType::CHECK_BOX, "check box" ); }
    CUISlider & asSlider( CUIControl & control )         { return as<CUISlider>( control, EControlType::SLIDER, "slider" ); }
    CUIProgressBar & asProgressBar( CUIControl & control ) { return as<CUIProgressBar>( control, EControlType::PROGRESS_BAR, "progress bar" ); }
    CUIScrollBox & asScrollBox( CUIControl & control )   { return as<CUIScrollBox>( control, EControlType::SCROLL_BOX, "scroll box" ); }
    CUIMeter & asMeter( CUIControl & control )           { return as<CUIMeter>( control, EControlType::METER, "meter" ); }

    // Scripts hold a control's counted proxy, never the control
    using NScriptObject::CObjectRef;

    //
    //  DESC: Get a handle's control. Throws once the control is freed.
    //
    CUIControl & Ctl( CObjectRef & ref )                               { return NScriptObject::Get<CUIControl>( ref ); }

    //
    //  DESC: Wrappers
    //
    void ChangeState( int state, CObjectRef & ref )                { Ctl( ref ).changeState( static_cast<EControlState>(state) ); }
    void SetActionType( const std::string & type, CObjectRef & ref ) { Ctl( ref ).setActionType( type ); }
    void PrepareSpriteScript( const std::string & key, CObjectRef & ref ) { Ctl( ref ).prepareSpriteScript( key ); }
    CObjectRef * FindControl( const std::string & name, CObjectRef & ref ) { return NScriptObject::ToRef( Ctl( ref ).findControl( name ) ); }
    uint Size( CObjectRef & ref )                                  { return (uint)Ctl( ref ).size(); }

    // Button list
    int GetActiveIndex( CObjectRef & ref )                         { return asButtonList( Ctl( ref ) ).getActiveIndex(); }
    void SetActiveIndex( int index, CObjectRef & ref )             { asButtonList( Ctl( ref ) ).setActiveIndex( index ); }

    // Check box
    bool GetToggleState( CObjectRef & ref )                        { return asCheckBox( Ctl( ref ) ).getToggleState(); }
    void SetToggleState( bool value, CObjectRef & ref )            { asCheckBox( Ctl( ref ) ).setToggleState( value ); }

    // Progress bar
    void SetProgressBarValue( float value, CObjectRef & ref )      { asProgressBar( Ctl( ref ) ).setProgressBarValue( value ); }
    float GetProgressBarValue( CObjectRef & ref )                  { return asProgressBar( Ctl( ref ) ).getProgressBarValue(); }
    void IncProgressBarValue( float value, CObjectRef & ref )      { asProgressBar( Ctl( ref ) ).incProgressBarValue( value ); }
    void SetProgressBarMinValue( float value, CObjectRef & ref )   { asProgressBar( Ctl( ref ) ).setProgressBarMinValue( value ); }
    float GetProgressBarMinValue( CObjectRef & ref )               { return asProgressBar( Ctl( ref ) ).getProgressBarMinValue(); }
    void SetProgressBarMaxValue( float value, CObjectRef & ref )   { asProgressBar( Ctl( ref ) ).setProgressBarMaxValue( value ); }
    float GetProgressBarMaxValue( CObjectRef & ref )               { return asProgressBar( Ctl( ref ) ).getProgressBarMaxValue(); }

    // Slider
    void SetSliderPosValue( float value, CObjectRef & ref )        { asSlider( Ctl( ref ) ).setSliderPosValue( value ); }
    float GetSliderPosValue( CObjectRef & ref )                    { return asSlider( Ctl( ref ) ).getSliderPosValue(); }
    void SetSliderMinValue( float value, CObjectRef & ref )        { asSlider( Ctl( ref ) ).setSliderMinValue( value ); }
    void SetSliderMaxValue( float value, CObjectRef & ref )        { asSlider( Ctl( ref ) ).setSliderMaxValue( value ); }

    // Scroll box
    CObjectRef * GetScrollBoxControl( uint index, CObjectRef & ref ) { return NScriptObject::ToRef( asScrollBox( Ctl( ref ) ).getScrollBoxControl( index ) ); }

    // Meter
    void SetMeterValue( double amount, CObjectRef & ref )          { asMeter( Ctl( ref ) ).setMeterValue( amount ); }
    void StartBangUp( double amount, CObjectRef & ref )            { asMeter( Ctl( ref ) ).startBangUp( amount ); }
    void IncBangUp( double amount, CObjectRef & ref )              { asMeter( Ctl( ref ) ).incBangUp( amount ); }
    void FastBang( CObjectRef & ref )                              { asMeter( Ctl( ref ) ).fastBang(); }
    bool IsBanging( CObjectRef & ref )                             { return asMeter( Ctl( ref ) ).isBanging(); }
    void ClearMeter( CObjectRef & ref )                            { asMeter( Ctl( ref ) ).clearMeter(); }


    //
    //  DESC: Register the class with AngelScript. Register CPoint first.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type. Its handles are the control's counted proxy.
        NScriptObject::RegisterCountedType( pEngine, "uiControl" );

        Throw( pEngine->RegisterObjectMethod("uiControl", "void setStringToList(string &in)",                                WRAP_REF(CUIControl, &CUIControl::setStringToList), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void createFontString(string &in, int spriteIndex = 0)",          WRAP_REF(CUIControl, static_cast<void (CUIControl::*)(const std::string &, int)>(&CUIControl::createFontString)), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void createFontString(int stringIndex = 0, int spriteIndex = 0)", WRAP_REF(CUIControl, static_cast<void (CUIControl::*)(int, int)>(&CUIControl::createFontString)),                 asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setActionType(string &in)",                                  WRAP_OBJ_LAST(SetActionType),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setExecutionAction(string &in)",                             WRAP_REF(CUIControl, &CUIControl::setExecutionAction), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void prepareSpriteScript(string &in)",                            WRAP_OBJ_LAST(PrepareSpriteScript),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void changeState(int)",                                           WRAP_OBJ_LAST(ChangeState),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "uiControl @ findControl(string &in)",                             WRAP_OBJ_LAST(FindControl),            asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("uiControl", "bool isDisabled() const",                   WRAP_REF(CUIControl, &CUIControl::isDisabled),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "bool isInactive() const",                   WRAP_REF(CUIControl, &CUIControl::isInactive),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "bool isActive() const",                     WRAP_REF(CUIControl, &CUIControl::isActive),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "bool isSelected() const",                   WRAP_REF(CUIControl, &CUIControl::isSelected),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "bool isSelectable() const",                 WRAP_REF(CUIControl, &CUIControl::isSelectable),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "const string & getName() const",            WRAP_REF(CUIControl, &CUIControl::getName),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "const string & getGroup() const",           WRAP_REF(CUIControl, &CUIControl::getGroup),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "const string & getFaction() const",         WRAP_REF(CUIControl, &CUIControl::getFaction),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "const string & getExecutionAction() const", WRAP_REF(CUIControl, &CUIControl::getExecutionAction), asCALL_GENERIC) );

        // Visible, position, rotation, and scale
        NScriptObject::Register( pEngine, "uiControl", true );

        // Sub control and button list
        Throw( pEngine->RegisterObjectMethod("uiControl", "uint size()",                               WRAP_OBJ_LAST(Size),                      asCALL_GENERIC) );

        // Button list
        Throw( pEngine->RegisterObjectMethod("uiControl", "int getActiveIndex() const",                WRAP_OBJ_LAST(GetActiveIndex),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setActiveIndex(int)",                  WRAP_OBJ_LAST(SetActiveIndex),            asCALL_GENERIC) );

        // Check box
        Throw( pEngine->RegisterObjectMethod("uiControl", "bool getToggleState() const",               WRAP_OBJ_LAST(GetToggleState),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setToggleState(bool)",                 WRAP_OBJ_LAST(SetToggleState),            asCALL_GENERIC) );

        // Progress bar
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setProgressBarValue(float)",           WRAP_OBJ_LAST(SetProgressBarValue),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "float getProgressBarValue() const",         WRAP_OBJ_LAST(GetProgressBarValue),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void incProgressBarValue(float)",           WRAP_OBJ_LAST(IncProgressBarValue),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setProgressBarMinValue(float)",        WRAP_OBJ_LAST(SetProgressBarMinValue),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "float getProgressBarMinValue() const",      WRAP_OBJ_LAST(GetProgressBarMinValue),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setProgressBarMaxValue(float)",        WRAP_OBJ_LAST(SetProgressBarMaxValue),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "float getProgressBarMaxValue() const",      WRAP_OBJ_LAST(GetProgressBarMaxValue),    asCALL_GENERIC) );

        // Slider
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setSliderPosValue(float)",             WRAP_OBJ_LAST(SetSliderPosValue),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "float getSliderPosValue() const",           WRAP_OBJ_LAST(GetSliderPosValue),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setSliderMinValue(float)",             WRAP_OBJ_LAST(SetSliderMinValue),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setSliderMaxValue(float)",             WRAP_OBJ_LAST(SetSliderMaxValue),         asCALL_GENERIC) );

        // Scroll box. Null when the index is out of range.
        Throw( pEngine->RegisterObjectMethod("uiControl", "uiControl @ getScrollBoxControl(uint)",     WRAP_OBJ_LAST(GetScrollBoxControl),       asCALL_GENERIC) );

        // Meter
        Throw( pEngine->RegisterObjectMethod("uiControl", "void setMeterValue(double)",                WRAP_OBJ_LAST(SetMeterValue),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void startBangUp(double)",                  WRAP_OBJ_LAST(StartBangUp),               asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void incBangUp(double)",                    WRAP_OBJ_LAST(IncBangUp),                 asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void fastBang()",                           WRAP_OBJ_LAST(FastBang),                  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "bool isBanging() const",                    WRAP_OBJ_LAST(IsBanging),                 asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("uiControl", "void clearMeter()",                         WRAP_OBJ_LAST(ClearMeter),                asCALL_GENERIC) );
    }
}
