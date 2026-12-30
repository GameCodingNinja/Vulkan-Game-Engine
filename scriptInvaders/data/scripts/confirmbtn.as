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

    string actionType = "back";
    string executionAction;
    string conformationMsg;

    if( control.getName() == "exit_btn" )
    {
        actionType = "quit_game";
        conformationMsg = "Do you want to\nquit the game?";
    }
    else if( control.getName() == "Key_Binding_reset_btn" )
    {
        actionType = "script_execute";
        executionAction = "keybindReset";
        conformationMsg = "Are you sure you want\nto reset keybinding back\nto the default settings?";
    }

    yesBtn.setActionType( actionType );
    yesBtn.setExecutionAction( executionAction );
    msgLbl.createFontString( conformationMsg );
}
