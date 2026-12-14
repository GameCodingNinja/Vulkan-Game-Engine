
//
//  FILE:  uicontrolfactory.cpp
//  DESC:  Creates controls by their controlType name, and links
//         the navigation nodes of a list of controls
//

// Physical component dependency
#include <gui/uicontrolfactory.h>

// Game lib dependencies
#include <gui/uicontrol.h>
#include <gui/uicontrolnavnode.h>
#include <gui/uilabel.h>
#include <gui/uibutton.h>
#include <gui/uisubcontrol.h>
#include <gui/uibuttonlist.h>
#include <gui/uicheckbox.h>
#include <gui/uislider.h>
#include <gui/uiprogressbar.h>
#include <gui/uiscrollbox.h>
#include <gui/uimeter.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

namespace NUIControlFactory
{
    namespace
    {
        typedef std::unique_ptr<CUIControl> (*CreateFunc)( const std::string & group );

        template<typename T>
        std::unique_ptr<CUIControl> createType( const std::string & group )
        {
            return std::make_unique<T>( group );
        }

        const std::map<std::string, CreateFunc> creatorMap =
        {
            {"label",        &createType<CUILabel>},
            {"button",       &createType<CUIButton>},
            {"sub_control",  &createType<CUISubControl>},
            {"button_list",  &createType<CUIButtonList>},
            {"check_box",    &createType<CUICheckBox>},
            {"slider",       &createType<CUISlider>},
            {"progress_bar", &createType<CUIProgressBar>},
            {"scroll_box",   &createType<CUIScrollBox>},
            {"meter",        &createType<CUIMeter>}
        };
    }


    //
    //  DESC: Create and load a control from its node. Throws on an unknown controlType.
    //
    std::unique_ptr<CUIControl> create( const XMLNode & xmlNode, const std::string & group )
    {
        const char * pType = xmlNode.getAttribute( "controlType" );

        return create( (pType != nullptr) ? pType : "", xmlNode, group );
    }


    //
    //  DESC: Create and load a control of a type from a node that doesn't name its type
    //
    std::unique_ptr<CUIControl> create( const std::string & type, const XMLNode & xmlNode, const std::string & group )
    {
        auto iter = creatorMap.find( type );
        if( iter == creatorMap.end() )
        {
            const char * pName = xmlNode.getAttribute( "name" );
            throw NExcept::CCriticalException( "Control Load Error!",
                NGenFunc::FormatString( "Unknown controlType \"%s\" (control \"%s\").\n\n%s\nLine: %d",
                    type, (pName != nullptr) ? pName : "", __FUNCTION__, __LINE__ ) );
        }

        std::unique_ptr<CUIControl> upControl = iter->second( group );
        upControl->loadFromXML( xmlNode );

        return upControl;
    }


    //
    //  DESC: Link the nav node of the control in this node, found by its own
    //        name, to the nodes its <navigate> names
    //
    void loadNavigation(
        const XMLNode & xmlNode,
        const std::map<std::string, CUIControlNavNode *> & navNodeMap,
        const std::string & context )
    {
        const XMLNode navNode = xmlNode.getChildNode( "navigate" );
        if( !navNode.isEmpty() )
        {
            const char * pName = xmlNode.getAttribute( "name" );
            auto ownIter = navNodeMap.find( (pName != nullptr) ? pName : "" );
            if( ownIter == navNodeMap.end() )
            {
                throw NExcept::CCriticalException( "Control Load Error!",
                    NGenFunc::FormatString( "A control with <navigate> needs a name (%s).\n\n%s\nLine: %d",
                        context, __FUNCTION__, __LINE__ ) );
            }

            const std::pair<const char *, EAction> linkAry[] =
                { {"up", EAction::UP}, {"down", EAction::DOWN}, {"left", EAction::LEFT}, {"right", EAction::RIGHT} };

            for( const auto & link : linkAry )
            {
                if( navNode.isAttributeSet( link.first ) )
                {
                    const std::string target = navNode.getAttribute( link.first );
                    auto iter = navNodeMap.find( target );
                    if( iter == navNodeMap.end() )
                    {
                        throw NExcept::CCriticalException( "Control Load Error!",
                            NGenFunc::FormatString( "Control \"%s\" navigates %s to \"%s\", which isn't a named control here (%s).\n\n%s\nLine: %d",
                                ownIter->first, link.first, target, context, __FUNCTION__, __LINE__ ) );
                    }

                    ownIter->second->setNode( link.second, iter->second );
                }
            }
        }
    }
}
