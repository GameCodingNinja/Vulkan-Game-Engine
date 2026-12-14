
//
//  FILE:  uicontrolfactory.h
//  DESC:  Creates controls by their controlType name, and links
//         the navigation nodes of a list of controls
//

#ifndef __ui_control_factory_h__
#define __ui_control_factory_h__

// Standard lib dependencies
#include <string>
#include <map>
#include <memory>

// Forward declaration(s)
class CUIControl;
class CUIControlNavNode;
struct XMLNode;

namespace NUIControlFactory
{
    // Create and load a control from its node. Throws on an unknown controlType.
    std::unique_ptr<CUIControl> create( const XMLNode & xmlNode, const std::string & group );

    // Create and load a control of a type, such as "progress_bar", from a node
    // that doesn't name its type. Throws on an unknown type.
    std::unique_ptr<CUIControl> create( const std::string & type, const XMLNode & xmlNode, const std::string & group );

    // Link the nav node of the control in this node, found by its own name,
    // to the nodes its <navigate> names. Throws on a name that isn't there.
    void loadNavigation(
        const XMLNode & xmlNode,
        const std::map<std::string, CUIControlNavNode *> & navNodeMap,
        const std::string & context );
}

#endif
