//
//  FILE:  deletefuncs.h
//  DESC:  Delete functions for pointers, vectors m.m.
//

#ifndef _deletefuncs_h
#define _deletefuncs_h

// Standard lib dependencies.
#include <map>
#include <unordered_map>
#include <set>
#include <list>
#include <vector>
#include <deque>
#include <algorithm>
#include <functional>

namespace NDelFunc
{
    //
    //  DESC: Templetized safe-delete function.
    //  PARAM: T *& ptr - A reference to a pointer of type T
    //
    template <class T>
    inline void Delete(T & ptr)
    {
        // Check for NULL-pointer
        if (ptr != NULL)
        {
            // Delete object pointed to.
            delete ptr;
            ptr = NULL;
        }
    }


    //
    //  DESC: Close file.
    //  PARAM: T *& ptr - A reference to a pointer of type T
    //
    template <class T>
    inline void CloseFileHandle(T & ptr)
    {
        // Check for NULL-pointer
        if (ptr != NULL)
        {
            // Close file pointed to.
            fclose(ptr);
            ptr = NULL;
        }
    }


    //
    //  DESC: Templetized safe-delete array  function.
    //  PARAM: T *& ptr - A reference to an array pointer of type T
    //
    template <class T>
    inline void DeleteArray(T & ptr)
    {
        // Check for NULL-pointer
        if (ptr != NULL)
        {
            // Delete object pointed to.
            delete [] ptr;
            ptr = NULL;
        }
    }


    //
    //  DESC: Templetized safe-delete function for vectors of pointers.
    //  PARAM: vector<T> & obj - A reference to a vector of objects of type T.
    //
    template <class T>
    inline void DeleteVectorPointers(std::vector<T> & obj)
    {
        // Loop through the vector and delete all objects pointed to.
        std::for_each(obj.begin(), obj.end(), Delete<T>);

        // Clear out the vector.
        obj.clear();
    }


    //
    //  DESC: Templetized safe-delete function for vectors of pointers.
    //  PARAM: vector<T> & obj - A reference to a vector of objects of type T.
    //
    template <class T>
    inline void DeleteVectorPointerArrays(std::vector<T> & obj)
    {
        // Loop through the vector and delete all objects pointed to.
        std::for_each(obj.begin(), obj.end(), DeleteArray<T>);

        // Clear out the vector.
        obj.clear();
    }


    //
    //  DESC: Templetized safe-delete function for a deque of pointers.
    //  PARAM: deque<T> & obj - A reference to a deque of objects of type T.
    //
    template <class T>
    inline void DeleteDequePointers(std::deque<T> & obj)
    {
        // Loop through the vector and delete all objects pointed to.
        std::for_each(obj.begin(), obj.end(), Delete<T>);

        // Clear out the deque.
        obj.clear();
    }


    //
    //  DESC: Templetized safe-delete function for lists of pointers.
    //  PARAM: list<T> & obj - A reference to a list of objects of type T.
    //
    template <class T>
    inline void DeleteListPointers(std::list<T> & obj)
    {
        // Loop through the list and delete all objects pointed to.
        std::for_each(obj.begin(), obj.end(), Delete<T>);

        // Clear out the list.
        obj.clear();
    }


    //
    //  DESC: Templetized safe-delete function for sets of pointers.
    //  NOTE: Sets are a very unique beast and can't be deleted
    //        in the same fashion as lists, vectors, Deques etc.
    //  PARAM: list<T> & obj - A reference to a list of objects of type T.
    //
    template <class T>
    inline void DeleteSetPointers(std::set<T> & obj)
    {
        // Loop through the list and delete all objects pointed to.
        for( auto it = obj.begin(); 
                 it != obj.end(); ++it )
        {
            delete (*it);
        }

        // Clear out the set.
        obj.clear();
    }


    //
    //  DESC: Templetized safe-delete function for maps where the 'second' is
    //        a pointer to an allocated object.
    //  PARAM: map<T> & obj - A reference to a map where the 'second' is an object
    //                        of type T.
    //
    template <class key, class ptr>
    inline void DeleteMapPointers(std::map<key, ptr> & obj)
    {
        // Loop through the map and delete all objects pointed to.
        for( auto iter = obj.begin();
                 iter != obj.end();
                 ++iter)
        {
            // Delete object pointed to by the dereferenced iterator..
            Delete(iter->second);
        }

        // Clear out the map.
        obj.clear();
    }

    template <class key, class ptr>
    inline void DeleteMapPointers(std::map<const key, ptr> & obj)
    {
        // Loop through the map and delete all objects pointed to.
        for( auto iter = obj.begin();
                 iter != obj.end();
                 ++iter)
        {
            // Delete object pointed to by the dereferenced iterator..
            Delete(iter->second);
        }

        // Clear out the map.
        obj.clear();
    }

    template <class key, class ptr>
    inline void DeleteMapArrayPointers(std::map<key, ptr> & obj)
    {
        // Loop through the map and delete all objects pointed to.
        for( auto iter = obj.begin();
                 iter != obj.end();
                 ++iter)
        {
            // Delete object pointed to by the dereferenced iterator..
            DeleteArray(iter->second);
        }

        // Clear out the map.
        obj.clear();
    }


    //
    //  DESC: Templetized safe-delete function for maps where the 'second' is
    //        a pointer to an allocated object.
    //  PARAM: map<T> & obj - A reference to a map where the 'second' is an object
    //                        of type T.
    //
    template <class key, class ptr>
    inline void DeleteUnorderedMapPointers(std::unordered_map<key, ptr> & obj)
    {
        // Loop through the map and delete all objects pointed to.
        for( auto iter = obj.begin();
                    iter != obj.end();
                    ++iter)
        {
            // Delete object pointed to by the dereferenced iterator..
            Delete(iter->second);
        }

        // Clear out the map.
        obj.clear();
    }

    template <class key, class ptr>
    inline void DeleteUnorderedMapPointers(std::unordered_map<const key, ptr> & obj)
    {
        // Loop through the map and delete all objects pointed to.
        for( auto iter = obj.begin();
                    iter != obj.end();
                    ++iter)
        {
            // Delete object pointed to by the dereferenced iterator..
            Delete(iter->second);
        }

        // Clear out the map.
        obj.clear();
    }


    //
    //  DESC: Templetized safe-delete function for maps where the 'second' is
    //        a pointer to an allocated object.
    //  PARAM: map<T> & obj - A reference to a map where the 'second' is an object
    //                        of type T.
    //
    template <class key, class ptr>
    inline void ReleaseMapPointers(std::map<key, ptr> & obj)
    {
        // Loop through the map and delete all objects pointed to.
        for( auto iter = obj.begin();
                 iter != obj.end();
                 ++iter)
        {
            // Have directX release the data
            Release( iter->second );
        }

        // Clear out the map.
        obj.clear();
    }
}

#endif
