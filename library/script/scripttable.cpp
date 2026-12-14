
//
//  FILE:  scripttable.cpp
//  DESC:  An object's scripts from its <scriptList>, with the
//         function pointers resolved at load
//

// Physical component dependency
#include <script/scripttable.h>

// Game lib dependencies
#include <script/scriptmanager.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>

//
//  DESC: Load the <scriptList> child of a node. Each fixed key takes the
//        index of its position; other keys follow in file order.
//
void CScriptTable::loadFromXML(
    const XMLNode & xmlNode,
    const std::string & defaultGroup,
    const std::string & context,
    std::span<const std::string_view> fixedKeys )
{
    const XMLNode scriptListNode = xmlNode.getChildNode( "scriptList" );
    if( !scriptListNode.isEmpty() )
    {
        m_scriptVec.clear();
        m_scriptVec.resize( fixedKeys.size() );
        for( size_t i = 0; i < fixedKeys.size(); ++i )
            m_scriptVec[i].key = fixedKeys[i];

        for( int i = 0; i < scriptListNode.nChildNode(); ++i )
        {
            const XMLNode scriptNode = scriptListNode.getChildNode( i );
            const std::string desc = NGenFunc::FormatString( "%s, script %d", context, i + 1 );

            if( std::strcmp( scriptNode.getName(), "script" ) != 0 )
            {
                throw NExcept::CCriticalException( "Script List Error!",
                    NGenFunc::FormatString( "<scriptList> takes only <script> elements, not <%s> (%s).\n\n%s\nLine: %d",
                        scriptNode.getName(), desc, __FUNCTION__, __LINE__ ) );
            }

            // The key is the one attribute that isn't an option, such as active="Control_Active"
            const char * pKey = nullptr;
            const char * pFuncName = nullptr;
            for( int j = 0; j < scriptNode.nAttribute(); ++j )
            {
                const XMLAttribute attr = scriptNode.getAttribute( j );
                if( (std::strcmp( attr.lpszName, "group" ) != 0) &&
                    (std::strcmp( attr.lpszName, "prepareOnInit" ) != 0) &&
                    (std::strcmp( attr.lpszName, "forceUpdate" ) != 0) )
                {
                    if( pKey != nullptr )
                    {
                        throw NExcept::CCriticalException( "Script List Error!",
                            NGenFunc::FormatString( "A script has two keys (%s, %s) (%s).\n\n%s\nLine: %d",
                                pKey, attr.lpszName, desc, __FUNCTION__, __LINE__ ) );
                    }

                    pKey = attr.lpszName;
                    pFuncName = attr.lpszValue;
                }
            }

            if( (pKey == nullptr) || (*pFuncName == 0) )
            {
                throw NExcept::CCriticalException( "Script List Error!",
                    NGenFunc::FormatString( "A script needs a key and a function, like <script active=\"Control_Active\"/> (%s).\n\n%s\nLine: %d",
                        desc, __FUNCTION__, __LINE__ ) );
            }

            // Use the fixed key's slot, or add one
            int index = find( pKey );
            if( index < 0 )
            {
                index = m_scriptVec.size();
                m_scriptVec.emplace_back();
                m_scriptVec.back().key = pKey;
            }
            else if( m_scriptVec[index].pFunc != nullptr )
            {
                throw NExcept::CCriticalException( "Script List Error!",
                    NGenFunc::FormatString( "The script key \"%s\" is set twice (%s).\n\n%s\nLine: %d",
                        pKey, desc, __FUNCTION__, __LINE__ ) );
            }

            std::string group = defaultGroup;
            if( scriptNode.isAttributeSet( "group" ) && (*scriptNode.getAttribute( "group" ) != 0) )
                group = scriptNode.getAttribute( "group" );

            SScript & rScript = m_scriptVec[index];
            rScript.prepareOnInit = NParseHelper::loadBool( scriptNode, "prepareOnInit", false, desc );
            rScript.forceUpdate = NParseHelper::loadBool( scriptNode, "forceUpdate", false, desc );

            try
            {
                rScript.pFunc = CScriptMgr::Instance().getPtrToFunc( group, pFuncName );
            }
            catch( NExcept::CCriticalException & ex )
            {
                throw NExcept::CCriticalException( ex.GetErrorTitle(), ex.GetErrorMsg() + "\n\n(" + desc + ")" );
            }
        }
    }
}


//
//  DESC: Get the index of a key, or -1 if there's none
//
int CScriptTable::find( std::string_view key ) const
{
    int index = -1;

    for( size_t i = 0; (i < m_scriptVec.size()) && (index < 0); ++i )
    {
        if( m_scriptVec[i].key == key )
            index = i;
    }

    return index;
}


//
//  DESC: Get the script at an index
//
const CScriptTable::SScript & CScriptTable::get( size_t index ) const
{
    return m_scriptVec[index];
}


//
//  DESC: Get the number of scripts, including the fixed keys
//
size_t CScriptTable::size() const
{
    return m_scriptVec.size();
}
