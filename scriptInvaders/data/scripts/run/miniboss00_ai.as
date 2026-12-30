
//
//  FILE:  miniboss00_ai.as
//  DESC:  mini_boss_00's AI: descend, fly across the map dropping mines in
//         the path of a player chasing it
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
//  DESC: Descend into the game, to a random height near the player's
//        (so the player learns where to go to avoid it)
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

        switch( randomInt( 0, 2 ) )
        {
            case 0:  yDestination = 0;   break;
            case 1:  yDestination = -33; break;
            default: yDestination = -50;
        }

        // Time for the distance to its destination at 200 pixels per second
        mEasingY.init( mNode.sprite.getPos().y, yDestination,
            abs( mNode.sprite.getPos().y - yDestination ) / NGameDefs::pixel_per_sec_200, NEasing::outSine );

        // Init the hit count
        mNode.data.hitCount = 0;
    }

    void reset()
    {
        mState = EAIS_INIT;
        mEasingY.clear();
    }

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;

        if( mState == EAIS_INIT )
        {
            init();
            mState = EAIS_ACTIVE;

            SoundMgr.play( "(run)", "mini_boss_00_descend" );
            SoundMgr.fadeTo( "(run)", "mini_boss_00_descend", 0.3, 1250 );
        }

        // Killed during the descent: the die script moves it now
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
//  DESC: Fly across the map. Runs next to the mine dropper (a parallel),
//        which reads its speed.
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

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;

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

            // Loop at the map boundary
            if( sprite.getPos().x < -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST + 50) )
                sprite.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            else if( sprite.getPos().x > (NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST - 20) )
                sprite.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );
        }

        return mState;
    }
}

//
//  DESC: Drop a mine behind it every so often while the player chases it:
//        the player is alive, behind it, close and lined up, and it's in
//        view. Each mine is thrown to the height the player ship is heading
//        for, so it's in its path. Never ends.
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

    int evaluate()
    {
        CSprite @sprite = mNode.sprite;

        // Dying (its collision is disabled when it's shot down): no more mines
        if( !sprite.isCollisionEnabled() )
            return mState;

        CSprite @playerShipSprite = gAIData.playerShipSprite;
        const float elapsed = HighResTimer.getElapsedTime();

        // Track the player ship's vertical speed (px/s, smoothed).
        // PORT: the elapsed > 0 guard avoids dividing by a zero frame time
        // (JS divides directly).
        if( mHasLastY && (elapsed > 0) )
            mPlayerVelY = (mPlayerVelY * 0.8) + (0.2 * (playerShipSprite.getPos().y - mPlayerLastY) * 1000 / elapsed);

        mPlayerLastY = playerShipSprite.getPos().y;
        mHasLastY = true;

        mMineTime -= elapsed;
        if( mMineTime > 0 )
            return mState;

        const int dirX = (sprite.getRot().y > 1) ? -1 : 1;
        const float behindX = -WrapDelta( playerShipSprite.getPos().x - sprite.getPos().x, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) * dirX;

        if( playerShipSprite.isCollisionEnabled() &&
            (behindX > 0) && (behindX < NGameDefs::MINI_BOSS_00_MINE_TRIGGER_DIST) &&
            (abs( playerShipSprite.getPos().y - sprite.getPos().y ) < NGameDefs::MINI_BOSS_00_MINE_TRIGGER_Y) &&
            gAIData.camera.inViewWrapped( sprite.getTransPos(), sprite.getNode().getRadius(), NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 ) )
        {
            // Where the player ship is heading, kept in its height range
            float targetY = playerShipSprite.getPos().y + (mPlayerVelY * NGameDefs::MINI_BOSS_00_MINE_LEAD) +
                float( randomInt( -int(NGameDefs::MINI_BOSS_00_MINE_SCATTER), int(NGameDefs::MINI_BOSS_00_MINE_SCATTER) ) );

            if( targetY < NGameDefs::MINI_BOSS_00_MINE_BOTTOM_Y )
                targetY = NGameDefs::MINI_BOSS_00_MINE_BOTTOM_Y;
            else if( targetY > NGameDefs::MINI_BOSS_00_MINE_TOP_Y )
                targetY = NGameDefs::MINI_BOSS_00_MINE_TOP_Y;

            // Leaves with the ship's speed (px/s)
            CNode @mineNode = gAIData.enemyShotStrategy.create( "mini_boss_00_mine" );
            if( mineNode !is null )
            {
                // The mine is the script's own object: pass the boss and its throw
                mineNode.getSprite().prepare( "shoot", sprite,
                    mNode.data.moveX * HighResTimer.getTimeScale() * 1000 / elapsed, targetY );
            }

            mMineTime = float( randomInt( int(NGameDefs::MINI_BOSS_00_MINE_INTERVAL_MIN),
                int(NGameDefs::MINI_BOSS_00_MINE_INTERVAL_MAX) ) );
        }

        return mState;
    }
}
