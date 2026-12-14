
//
//  FILE:  uicontrolnavnode.h
//  DESC:  A control's links to the controls the up, down, left,
//         and right actions move to
//

#ifndef __ui_control_nav_node_h__
#define __ui_control_nav_node_h__

// Game lib dependencies
#include <gui/uidefs.h>

// Forward declaration(s)
class CUIControl;

class CUIControlNavNode
{
public:

    CUIControlNavNode( CUIControl * pControl ) : m_pControl( pControl )
    {}

    // Get the control
    CUIControl * getControl() const
    { return m_pControl; }

    // Set/Get the node an action moves to
    void setNode( EAction action, CUIControlNavNode * pNode )
    { m_pNodeAry[index( action )] = pNode; }

    CUIControlNavNode * getNode( EAction action ) const
    { return m_pNodeAry[index( action )]; }

private:

    // Up, down, left, and right are 1, 2, 4, and 8
    static int index( EAction action )
    { return (action == EAction::UP) ? 0 : (action == EAction::DOWN) ? 1 : (action == EAction::LEFT) ? 2 : 3; }

    // The control. Not owned.
    CUIControl * m_pControl;

    // The nodes the up, down, left, and right actions move to. Not owned.
    CUIControlNavNode * m_pNodeAry[4] = {};
};

#endif
