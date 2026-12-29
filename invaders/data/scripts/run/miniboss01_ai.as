//
//  FILE:  miniboss01_ai.as
//  DESC:  mini_boss_01's AI: descend to the player's height, then seek and
//         destroy (chase the player across the map). Ported from the
//         JavaScript game's miniboss01aiscripts.js.
//

//
//  DESC: Register the mini_boss_01 AI scripts and load its tree
//
void MiniBoss01_RegisterAI()
{
    AIMgr.registerLeaf( "AI_MiniBoss01_Descend" );
    AIMgr.registerLeaf( "AI_MiniBoss01_Seek_and_Destroy" );

    AIMgr.loadFromXML( "data/objects/ai/mini_boss_01.ai" );
}

//
//  DESC: Descend into the game, to the player ship's height
//
class AI_MiniBoss01_Descend
{
    CMiniBossNode mNode;
    CEasing mEasingY;
    int mState = EAIS_INIT;

    AI_MiniBoss01_Descend( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void init()
    {
        CSprite @sprite = mNode.sprite;

        // Calculated to move in pixels per second
        mEasingY.init(
            sprite.getPos().y, gAIData.playerShipSprite.getPos().y,
            abs( sprite.getPos().y - gAIData.playerShipSprite.getPos().y ) / PIXEL_PER_SEC_200,
            NEasing::outSine );

        mNode.data.alive = true;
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

            SoundMgr.play( "(run)", "mini_boss_01_loop_sound", true );
            SoundMgr.fadeTo( "(run)", "mini_boss_01_loop_sound", 1.0, 4000 );
        }

        // Killed during the descent: the die script moves it now
        if( (mState == EAIS_ACTIVE) && sprite.isCollisionEnabled() )
        {
            mEasingY.execute();
            sprite.setPos( sprite.getPos().x, mEasingY.getValue() );

            if( mEasingY.isFinished() )
                mState = EAIS_SUCCESS;
        }

        return mState;
    }
}

//
//  DESC: Seek and destroy: fly across the map, chasing the player ship's
//        height and turning around to the shortest way to it
//
class AI_MiniBoss01_Seek_and_Destroy
{
    CMiniBossNode mNode;
    CEasing mEasingX;
    CEasing mEasingY;
    int mState = EAIS_INIT;

    AI_MiniBoss01_Seek_and_Destroy( AINodeData @nodeData, AIHead @head, CSprite @sprite )
    {
        mNode.setup( nodeData, head, sprite );
    }

    void init()
    {
        CSprite @sprite = mNode.sprite;

        // Calculated to move in pixels per second
        if( sprite.getRot().y > 1 )
            mEasingX.init( mEasingX.getValue(), -X_EASING_SPEED, 2, NEasing::linear );
        else
            mEasingX.init( mEasingX.getValue(), X_EASING_SPEED, 2, NEasing::linear );

        mEasingY.init(
            sprite.getPos().y, gAIData.playerShipSprite.getPos().y,
            abs( sprite.getPos().y - gAIData.playerShipSprite.getPos().y ) / PIXEL_PER_SEC_100,
            NEasing::linear );
    }

    void reset()
    {
        mState = EAIS_INIT;
        mEasingX.clear();
        mEasingY.clear();
    }

    //
    //  DESC: Handle the seek
    //
    int evaluate()
    {
        CSprite @sprite = mNode.sprite;
        CSprite @playerShipSprite = gAIData.playerShipSprite;

        // Do first time inits
        if( mState == EAIS_INIT )
        {
            init();
            mState = EAIS_ACTIVE;
        }
        else if( mState == EAIS_ACTIVE )
        {
            mEasingX.execute();
            mEasingY.execute();

            sprite.incPos( mEasingX.getValue() * HighResTimer.getTimeScale() );

            if( mNode.data.alive )
                sprite.setPos( sprite.getPos().x, mEasingY.getValue() );

            // Loop the player strategy and camera
            if( sprite.getPos().x < -(GAMEPLAY_LOOPING_WRAP_DIST + 50) )
            {
                sprite.incPos( GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            }
            else if( sprite.getPos().x > (GAMEPLAY_LOOPING_WRAP_DIST - 20) )
            {
                sprite.incPos( -(GAMEPLAY_LOOPING_WRAP_DIST * 2) );
            }

            if( mNode.data.alive )
            {
                float yPixelPerSec = PIXEL_PER_SEC_200;

                if( !gAIData.camera.inViewX( sprite.getTransPos(), sprite.getNode().getRadius() ) )
                {
                    yPixelPerSec = PIXEL_PER_SEC_300;

                    const float wrapDist = GAMEPLAY_LOOPING_WRAP_DIST * 2;
                    const float directDiff = playerShipSprite.getPos().x - sprite.getPos().x;
                    const float directDist = abs( directDiff );

                    if( directDist > 800 )
                    {
                        const float wrappedDist = wrapDist - directDist;
                        bool shouldGoRight;

                        if( wrappedDist < directDist )
                            shouldGoRight = (directDiff < 0);
                        else
                            shouldGoRight = (directDiff > 0);

                        if( shouldGoRight && (sprite.getRot().y > 1) )
                        {
                            // Flip the ship facing right
                            sprite.setRot();
                            mEasingX.init( mEasingX.getValue(), X_EASING_SPEED, 2, NEasing::linear );
                        }
                        else if( !shouldGoRight && (sprite.getRot().y < 1) )
                        {
                            // Flip the ship facing left
                            sprite.setRot( 0, 180 );
                            mEasingX.init( mEasingX.getValue(), -X_EASING_SPEED, 2, NEasing::linear );
                        }
                    }
                }

                if( mEasingY.isFinished() )
                {
                    mEasingY.init(
                        mEasingY.getValue(), playerShipSprite.getPos().y,
                        abs( mEasingY.getValue() - playerShipSprite.getPos().y ) / yPixelPerSec,
                        NEasing::linear );
                }
            }
        }

        return mState;
    }
}
