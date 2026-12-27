
//
//  FILE:  run.as
//  DESC:  Run state sprite scripts
//

//
//  DESC: Spin the 3D cube while the game runs
//  NOTE: The script waits a frame: the update that activates the node
//        runs behind the pause menu, and shouldn't turn it.
//
void Cube_Spin( CSprite & sprite )
{
    Suspend();

    while( true )
    {
        float rot = 0.1 * HighResTimer.getElapsedTime();
        sprite.incRot( rot, rot, rot );
        Suspend();
    }
}
