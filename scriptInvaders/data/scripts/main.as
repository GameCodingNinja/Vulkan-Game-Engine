
//
//  FILE:  main.as
//  DESC:  The game's main function. The C++ host runs it once per
//         frame, up to each Suspend(), and stops when it returns.
//

void main()
{
    CGame game;
    game.init();

    // One frame per pass
    while( game.gameLoop() )
        Suspend();

    game.destroy();
}
