//
//  FILE:  miniboss00_ai.as
//  DESC:  mini_boss_00's AI: descend, fly across the map dropping mines in
//         the path of a player chasing it. Ported from the JavaScript
//         game's miniboss00aiscripts.js.
//

//
//  DESC: Register the mini_boss_00 AI scripts and load its tree
//
void MiniBoss00_RegisterAI()
{
    AIMgr.registerLeaf( "AI_MiniBoss00_Descend" );
    AIMgr.registerLeaf( "AI_MiniBoss00_Go" );
    AIMgr.registerLeaf( "AI_MiniBoss00_DropMines" );

    AIMgr.loadFromXML( "data/objects/ai/mini_boss_00.ai" );
}

//
//  DESC: Descend into the game, to a random height near the player's (so
//        the player learns where to go to avoid it)
//
class AI_MiniBoss00_Descend
{
    CMiniBossNode mNode;
    CEasing mEasingY;
    int mState = EAIS_INIT;

    AI_MiniBoss00_Descend( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void init()
    {
        float yDestination;

        // Randomly select its Y offset to force to the player's height
        const int pick = RandomInt( 0, 2 );
        if( pick == 0 )
            yDestination = 0;
        else if( pick == 1 )
            yDestination = -33;
        else
            yDestination = -50;

        // Time for the distance to its destination at 200 pixels per second
        mEasingY.init(
            mNode.sprite.getPos().y, yDestination,
            abs( mNode.sprite.getPos().y - yDestination ) / PIXEL_PER_SEC_200,
            NEasing::outSine );
    }

    void reset()
    {
        mState = EAIS_INIT;
        mEasingY.clear();
    }

    //
    //  DESC: Handle the descend
    //
    int evaluate()
    {
        CSprite @sprite = mNode.sprite;

        // Do first time inits
        if( mState == EAIS_INIT )
        {
            init();
            mState = EAIS_ACTIVE;

            SoundMgr.play( "(run)", "mini_boss_00_descend" );
            SoundMgr.fadeTo( "(run)", "mini_boss_00_descend", 0.3, 1250 );
        }

        // Killed during the descent: the die script moves it now (it runs
        // before this leaf, which would put the mini-boss back on its
        // descent and start its loop sound after the kill)
        if( (mState == EAIS_ACTIVE) && sprite.isCollisionEnabled() )
        {
            mEasingY.execute();
            sprite.setPos( sprite.getPos().x, mEasingY.getValue() );

            if( mEasingY.isFinished() )
            {
                mState = EAIS_SUCCESS;

                SoundMgr.play( "(run)", "mini_boss_00_loop_sound", true );
                SoundMgr.fadeTo( "(run)", "mini_boss_00_loop_sound", 0.7, 1000 );
                SoundMgr.fadeTo( "(run)", "mini_boss_00_descend", 0.0, 500 );
            }
        }

        return mState;
    }
}

//
//  DESC: Fly across the map. Runs next to AI_MiniBoss00_DropMines (a
//        parallel), which reads its speed (moveX, px a frame at 60 fps).
//
class AI_MiniBoss00_Go
{
    CMiniBossNode mNode;
    CEasing mEasingX;
    int mState = EAIS_INIT;

    AI_MiniBoss00_Go( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void init()
    {
        // Calculated to move in pixels per second
        if( mNode.sprite.getRot().y > 1 )
            mEasingX.init( mEasingX.getValue(), -20, 3, NEasing::linear );
        else
            mEasingX.init( mEasingX.getValue(), 20, 3, NEasing::linear );
    }

    void reset()
    {
        mState = EAIS_INIT;
        mEasingX.clear();
        mNode.data.moveX = 0;
    }

    //
    //  DESC: Handle the flight
    //
    int evaluate()
    {
        CSprite @sprite = mNode.sprite;

        // Do first time inits
        if( mState == EAIS_INIT )
        {
            init();
            mState = EAIS_ACTIVE;
        }

        if( mState == EAIS_ACTIVE )
        {
            mEasingX.execute();
            mNode.data.moveX = mEasingX.getValue();
            sprite.incPos( mNode.data.moveX * HighResTimer.getTimeScale() );

            // Loop the player strategy and camera
            if( sprite.getPos().x < -(GAMEPLAY_LOOPING_WRAP_DIST + 50) )
            {
                sprite.incPos( GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            }
            else if( sprite.getPos().x > (GAMEPLAY_LOOPING_WRAP_DIST - 20) )
            {
                sprite.incPos( -(GAMEPLAY_LOOPING_WRAP_DIST * 2) );
            }
        }

        return mState;
    }
}

//
//  DESC: Drop a mine behind it every so often while the player chases it:
//        the player is alive, behind it, close and lined up, and it's in
//        view (not while it's dying). Never ends.
//
class AI_MiniBoss00_DropMines
{
    CMiniBossNode mNode;
    int mState = EAIS_ACTIVE;
    float mMineTime = 0;
    bool mHasLastY = false;
    float mPlayerLastY = 0;
    float mPlayerVelY = 0;

    AI_MiniBoss00_DropMines( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void reset()
    {
        mState = EAIS_ACTIVE;
        mMineTime = 0;
        mHasLastY = false;
        mPlayerLastY = 0;
        mPlayerVelY = 0;
    }

    //
    //  DESC: Drop the mines
    //
    int evaluate()
    {
        CSprite @sprite = mNode.sprite;

        // Dying (its collision is disabled when it's shot down): no more mines
        if( !sprite.isCollisionEnabled() )
            return mState;

        CSprite @playerShipSprite = gAIData.playerShipSprite;
        const float elapsed = HighResTimer.getElapsedTime();

        // Track the player ship's vertical speed (px/s, smoothed)
        if( mHasLastY && (elapsed > 0) )
            mPlayerVelY = (mPlayerVelY * 0.8) +
                (0.2 * (playerShipSprite.getPos().y - mPlayerLastY) * 1000 / elapsed);

        mPlayerLastY = playerShipSprite.getPos().y;
        mHasLastY = true;

        mMineTime -= elapsed;
        if( mMineTime > 0 )
            return mState;

        const int dirX = (sprite.getRot().y > 1) ? -1 : 1;
        const float behindX = -WrapDelta(
            playerShipSprite.getPos().x - sprite.getPos().x,
            GAMEPLAY_LOOPING_WRAP_DIST * 2 ) * dirX;

        if( playerShipSprite.isCollisionEnabled() &&
            (behindX > 0) && (behindX < MINI_BOSS_00_MINE_TRIGGER_DIST) &&
            (abs( playerShipSprite.getPos().y - sprite.getPos().y ) < MINI_BOSS_00_MINE_TRIGGER_Y) &&
            gAIData.camera.inViewWrapped(
                sprite.getTransPos(), sprite.getNode().getRadius(), GAMEPLAY_LOOPING_WRAP_DIST * 2 ) )
        {
            // Where the player ship is heading, kept in its height range
            float targetY = playerShipSprite.getPos().y +
                (mPlayerVelY * MINI_BOSS_00_MINE_LEAD) +
                RandomInt( -MINI_BOSS_00_MINE_SCATTER, MINI_BOSS_00_MINE_SCATTER );

            if( targetY < MINI_BOSS_00_MINE_BOTTOM_Y )
                targetY = MINI_BOSS_00_MINE_BOTTOM_Y;
            else if( targetY > MINI_BOSS_00_MINE_TOP_Y )
                targetY = MINI_BOSS_00_MINE_TOP_Y;

            // Leaves with the ship's speed (px/s)
            CNode @mineNode = gAIData.enemyShotStrategy.create( "mini_boss_00_mine" );
            if( mineNode !is null )
            {
                const float velocityX = (elapsed > 0) ?
                    (mNode.data.moveX * HighResTimer.getTimeScale() * 1000 / elapsed) : 0;

                mineNode.getSprite().prepare( "shoot", sprite, velocityX, targetY );
            }

            mMineTime = RandomInt( MINI_BOSS_00_MINE_INTERVAL_MIN, MINI_BOSS_00_MINE_INTERVAL_MAX );
        }

        return mState;
    }
}
