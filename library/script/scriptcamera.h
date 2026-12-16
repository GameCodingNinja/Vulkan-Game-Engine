
//
//  FILE:  scriptcamera.h
//  DESC:  CCamera and CCameraMgr AngelScript registration
//

#ifndef __script_camera_h__
#define __script_camera_h__

namespace NScriptCamera
{
    // Register CCamera and the CameraMgr global. Register CPoint first.
    // Camera handles are references to the manager's cameras, never
    // copies, so projection rebuilds stay visible. CameraMgr.clear()
    // isn't bound: strategies and scripts keep references to cameras.
    void Register();
}

#endif
