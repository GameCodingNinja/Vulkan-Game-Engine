
//
//  FILE:  scriptref.h
//  DESC:  A counted script handle to an object C++ owns. Scripts hold
//         the proxy instead of the object, so a handle kept after C++
//         frees the object reads null instead of freed memory. The
//         owner makes it on the first request, holds one reference,
//         and detaches it in its destructor. The proxy lives until its
//         last handle is released. Not thread safe.
//

#pragma once

template<class T>
class CScriptRef
{
public:

    // Constructor. The owner holds the first reference.
    explicit CScriptRef( T * pObject ) : m_pObject(pObject), m_count(1)
    {}

    // Add a reference
    void addRef()
    { ++m_count; }

    // Release a reference. Frees the proxy on the last one.
    void release()
    {
        if( --m_count == 0 )
            delete this;
    }

    // Get the object, or null once it's freed
    T * get() const
    { return m_pObject; }

    // The owner is being freed: forget it and drop its reference
    void detach()
    {
        m_pObject = nullptr;
        release();
    }

private:

    // Only release() frees the proxy
    ~CScriptRef() = default;

    // The object, or null once it's freed
    T * m_pObject;

    // Reference count
    int m_count;
};
