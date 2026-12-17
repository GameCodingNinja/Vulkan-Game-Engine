//
//  FILE NAME:  confirmbtn.as
//

//
//  Execution script for a button control to change to the confirmation menu
//
void ConfirmBtn_execute( uiControl & control )
{
    uiControl @yesBtn = MenuMgr.getMenu( "confirmation_menu" ).getControl( "yes_btn" );
    uiControl @msgLbl = MenuMgr.getMenu( "confirmation_menu" ).getControl( "message_lbl" );
    
    string actionType;
    string executionAction;
    string conformationMsg;
    
    if( control.getName() == "exit_btn" )
    {
        actionType = "quit_game";
        conformationMsg = "Do you want to\nquit the game?";
    }
    else if( control.getName() == "continue_btn" )
    {
        actionType = "game_state_change";
        conformationMsg = "Are you sure you\nwant to continue\non to the next state?";
        executionAction = "level_1_state";
    }
    else if( control.getName() == "main_menu_btn" )
    {
        actionType = "game_state_change";
        conformationMsg = "Are you sure you\nwant to go back to\nthe main menu?";
        executionAction = "title_screen_state";
    }
    else if( control.getName() == "Key_Binding_reset_btn" )
    {
        actionType = "back";
        conformationMsg = "Are you sure you want\nto reset keybinding back\nto the default settings?";
        executionAction = "keybind_reset";
    }
    
    yesBtn.setActionType( actionType );
    yesBtn.setExecutionAction( executionAction );
    msgLbl.createFontString( conformationMsg );
}

//
//  Execution script for the confirmation menu's yes button,
//  run after its action
//
void ConfirmYesBtn_execute( uiControl & control )
{
    if( control.getExecutionAction() == "keybind_reset" )
        KeyBindBtn_reset( control );
}
