
//
//  FILE:  strategyloader.h
//  DESC:  Loads .loader files, which add strategies and create their
//         instances. The list table maps a load group such as -run-
//         to .loader files, so a state loads its instances by group
//         and a game can reload part of a level.
//

#pragma once

// Physical component dependency
#include <managers/managerbase.h>

// Standard lib dependencies
#include <string>
#include <vector>

// Forward declaration(s)
struct XMLNode;
class CStrategy;

class CStrategyLoader : public CManagerBase
{
public:

    // Get the instance of the singleton class
    static CStrategyLoader & Instance()
    {
        static CStrategyLoader strategyLoader;
        return strategyLoader;
    }

    // Load the .loader files of a group, or of several. Throws on an
    // unknown group.
    void loadGroup( const std::string & group );
    void loadGroupLst( const std::vector<std::string> & groupVec );

    // Load a .loader file
    void load( const std::string & file );

private:

    // Constructor
    CStrategyLoader();

    // Destructor
    virtual ~CStrategyLoader();

    // Load a <strategy> element
    void loadStrategyFromXML( const XMLNode & xmlNode, const std::string & file );

    // Create the instance a <node> element describes
    void loadNodeFromXML(
        CStrategy & strategy,
        const XMLNode & xmlNode,
        const std::string & defaultName,
        const std::string & defaultGroup,
        bool defaultIdSet,
        int defaultId,
        const std::string & context );
};
