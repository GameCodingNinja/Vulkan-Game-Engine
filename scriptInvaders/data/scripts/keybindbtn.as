//
//  FILE NAME:  keybindbtn.as
//

//
//  Handle init
//
void KeyBindBtn_init( uiControl & control )
{
    array<uiControl @> deviceAry = {
        control.findControl("keyboard"),
        control.findControl("mouse"),
        control.findControl("gamepad")};

    for( uint i = 0; i < deviceAry.length(); ++i )
    {
        bool configurable = false;
        string actionStr = ActionMgr.getDeviceActionStr( i, control.getName(), configurable );

        if( actionStr.isEmpty() )
            deviceAry[i].createFontString( "NA" );
        else
            deviceAry[i].createFontString( actionStr );

        if( !configurable )
            deviceAry[i].changeState( NControlState::DISABLE );
    }
}

//
//  Handle execute event
//
void KeyBindBtn_execute( uiControl & control )
{
    // Disable all action checking so that most buttons can be key mapped
    // without being acted on
    ActionMgr.enableAction(false);
}

//
//  Handle event. While actions are off, the menu manager sends the
//  selected control the next key, mouse button, or gamepad button
//  release, with its code.
//
void KeyBindBtn_event( uiControl & control, uint type, int code )
{
    if( !ActionMgr.isAction() && control.isSelected() )
    {
        if( type == NEvents::EVENT_KEY_UP )
            KeyBindBtn_bindButtonPress( control, type, NDeviceId::KEYBOARD, code );

        else if( type == NEvents::EVENT_MOUSE_BUTTON_UP )
            KeyBindBtn_bindButtonPress( control, type, NDeviceId::MOUSE, code );

        else if( type == NEvents::EVENT_GAMEPAD_BUTTON_UP )
            KeyBindBtn_bindButtonPress( control, type, NDeviceId::GAMEPAD, code );
    }
}

//
//  Bind button press to action
//
void KeyBindBtn_bindButtonPress( uiControl & control, uint type, int deviceId, int code )
{
    string labelStr = "keyboard";
    if( deviceId == NDeviceId::MOUSE )
        labelStr = "mouse";
    else if( deviceId == NDeviceId::GAMEPAD )
        labelStr = "gamepad";

    // Escape or Enter cancels the key mapping.
    if( (deviceId != NDeviceId::KEYBOARD) ||
        ((code != NKeyCodes::KEYCODE_ESCAPE) && (code != NKeyCodes::KEYCODE_RETURN)) )
    {
        // Reset the action
        bool configurable = false;
        string unboundAction;
        string componetIdStr = ActionMgr.resetAction( deviceId, control.getName(), code, unboundAction, configurable );

        // Empty for a key this engine has no name for, or a key refused
        if( configurable && !componetIdStr.isEmpty() )
        {
            // Reset the string Id
            uiControl @labelCtrl = control.findControl( labelStr );
            if( labelCtrl !is null )
            {
                labelCtrl.createFontString( componetIdStr );
                labelCtrl.prepareSpriteScript( "changed" );

                // Save the key binding changes to file
                ActionMgr.saveToFile();
            }

            // The action of the same group that had this key is now unbound: show it on its button
            if( !unboundAction.isEmpty() )
            {
                uiControl @scrollBoxCtrl = MenuMgr.getMenu( "key_bindings_menu" ).getControl( "key_binding_scroll_box" );
                uint size = scrollBoxCtrl.size();

                for( uint i = 0; i < size; ++i )
                {
                    uiControl @scrollCtrl = scrollBoxCtrl.getScrollBoxControl(i);
                    if( scrollCtrl.getName() == unboundAction )
                    {
                        uiControl @unboundLabel = scrollCtrl.findControl( labelStr );
                        if( unboundLabel !is null )
                        {
                            bool unboundConfigurable = false;
                            unboundLabel.createFontString(
                                ActionMgr.getDeviceActionStr( deviceId, unboundAction, unboundConfigurable ) );
                            unboundLabel.prepareSpriteScript( "changed" );
                        }
                    }
                }
            }
        }
    }

    // Re-enable action checking
    ActionMgr.enableAction();

    // Dispatch a message to clear the selected control and put it back into active state
    DispatchEvent( NMenuEvent::REACTIVATE );
}

//
//  Handle resettings of key bind buttons, run by the confirmation
//  menu's yes button's keybindReset script
//
void Control_OnKeybindReset( uiControl & control )
{
    // Reset the key bindings for all controls and save
    ActionMgr.resetKeyBindingsToDefault();

    // Since the above reset all the keybinding to the default value,
    // Need to do the below to reload the data into the scroll box
    uiControl @scrollBoxCtrl = MenuMgr.getMenu( "key_bindings_menu" ).getControl( "key_binding_scroll_box" );
    uint size = scrollBoxCtrl.size();

    for( uint i = 0; i < size; ++i )
    {
        uiControl @scrollCtrl = scrollBoxCtrl.getScrollBoxControl(i);
        if( scrollCtrl.getFaction() == "key_binding_btn" )
            KeyBindBtn_init( scrollCtrl );
    }

    DispatchEvent( NMenuEvent::BACK_ACTION );
}
