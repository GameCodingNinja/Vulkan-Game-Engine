
//
//  FILE:  scrollparam.cpp
//  DESC:  The scroll repeat a menu or control allows: which of the
//         up, down, left, and right actions repeat, and how fast
//

// Physical component dependency
#include <gui/scrollparam.h>

// Game lib dependencies
#include <gui/uidefs.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Load the scroll data from the node's <scroll> child
//
void CScrollParam::loadFromXML( const XMLNode & xmlNode, const std::string & context )
{
    const XMLNode scrollNode = xmlNode.getChildNode( "scroll" );
    if( !scrollNode.isEmpty() )
    {
        // A scroll box also reads scrollSpeed and pageSpeed
        NParseHelper::checkAttributes( scrollNode, {"startDelay", "scrollDelay", "up", "down", "left", "right", "scrollSpeed", "pageSpeed"}, context );

        m_startDelay = (int)NParseHelper::loadFloat( scrollNode, "startDelay", 0, 1, 100000, context );
        m_scrollDelay = (int)NParseHelper::loadFloat( scrollNode, "scrollDelay", 0, 1, 100000, context );

        if( (m_startDelay < 1) || (m_scrollDelay < 1) )
        {
            throw NExcept::CCriticalException( "Scroll Load Error!",
                NGenFunc::FormatString( "<scroll> needs a startDelay and scrollDelay of 1 or more (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }

        const char * attrAry[] = { "up", "down", "left", "right" };
        for( int i = 0; i < 4; ++i )
        {
            if( NParseHelper::loadBool( scrollNode, attrAry[i], false, context ) )
                m_scrollMsgAry[i] = NMenuEvent::SCROLL_UP + i;
        }
    }
}


//
//  DESC: Get the scroll event to repeat for an action event, or -1
//
int CScrollParam::getScrollMsg( int actionMsg ) const
{
    int msg = -1;

    const int index = actionMsg - NMenuEvent::UP_ACTION;
    if( (index >= 0) && (index < 4) )
        msg = m_scrollMsgAry[index];

    return msg;
}


//
//  DESC: Get the delay before the first scroll and between the rest
//
int CScrollParam::getStartDelay() const
{
    return m_startDelay;
}

int CScrollParam::getScrollDelay() const
{
    return m_scrollDelay;
}
