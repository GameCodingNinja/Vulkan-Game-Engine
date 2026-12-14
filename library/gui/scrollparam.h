
//
//  FILE:  scrollparam.h
//  DESC:  The scroll repeat a menu or control allows: which of the
//         up, down, left, and right actions repeat, and how fast
//

#ifndef __scroll_param_h__
#define __scroll_param_h__

// Standard lib dependencies
#include <array>
#include <string>

// Forward declaration(s)
struct XMLNode;

class CScrollParam
{
public:

    // Load the scroll data from the node's <scroll> child. Throws on bad data.
    void loadFromXML( const XMLNode & xmlNode, const std::string & context );

    // Get the scroll event to repeat for an up, down, left, or right
    // action event, or -1 when that action doesn't scroll
    int getScrollMsg( int actionMsg ) const;

    // Get the delay before the first scroll and between the rest, in milliseconds
    int getStartDelay() const;
    int getScrollDelay() const;

private:

    // The scroll event for each action, indexed from NMenuEvent::UP_ACTION. -1 doesn't scroll.
    std::array<int, 4> m_scrollMsgAry = { -1, -1, -1, -1 };

    // The delay of the first scroll message
    int m_startDelay = 0;

    // The delay of the rest of the scroll messages
    int m_scrollDelay = 0;
};

#endif
