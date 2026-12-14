//
//  FILE:  smartpointers.h
//  DESC:  Smart pointer template classes
//

#ifndef _smart_pointers_h_
#define _smart_pointers_h_

namespace NSmart
{
    //
    //  DESC: Smart pointer for file handlers
    //  PARAM: T *& ptr - A reference to a pointer of type T
    //
    template <class T>
    class scoped_filehandle_ptr
    {
    public:

        scoped_filehandle_ptr(const scoped_filehandle_ptr&) = delete;
        scoped_filehandle_ptr& operator=(const scoped_filehandle_ptr&) = delete;

        explicit scoped_filehandle_ptr(T * p = nullptr) : ptr(p)
        {}

        ~scoped_filehandle_ptr()
        { freePtr(); }

        void reset(T * p = nullptr)
        {
            freePtr();
            ptr = p;
        }

        T* release()
        {
            T *t = ptr;
            ptr = nullptr;
            return t;
        }

        bool isNull()
        { return (ptr == nullptr); }

        T * get()
        { return ptr; }

        T * operator->()
        { return ptr; }

        T & operator*()
        { return *ptr; }

    private:

        void freePtr()
        {
            if( !isNull() )
            {
                fclose( ptr );
                ptr = nullptr;
            }
        }

    private:

        T * ptr;
    };


    //
    //  DESC: Smart pointer for file handlers
    //  PARAM: T *& ptr - A reference to a pointer of type T
    //
    template <class T>
    class scoped_com_ptr
    {
    public:

        scoped_com_ptr(const scoped_com_ptr&) = delete;
        scoped_com_ptr& operator=(const scoped_com_ptr&) = delete;

        explicit scoped_com_ptr(T * p = nullptr) : ptr(p)
        {}

        ~scoped_com_ptr()
        { freePtr(); }

        void reset(T * p = nullptr)
        {
            freePtr();
            ptr = p;
        }

        T* release()
        {
            T *t = ptr;
            ptr = nullptr;
            return t;
        }

        bool isNull()
        { return (ptr == nullptr); }

        T * get()
        { return ptr; }

        T * operator->()
        { return ptr; }

    private:

        void freePtr()
        {
            if( !isNull() )
            {
                ptr->Release();
                ptr = nullptr;
            }
        }

    private:

        T * ptr;
    };

}


#endif
