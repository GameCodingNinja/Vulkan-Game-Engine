
//
//  FILE:  physicsworld2d.h
//  DESC:  Wrapper class for a Box2D world
//

#ifndef __physics_world_2d_h__
#define __physics_world_2d_h__

// Box2D lib dependencies
#include <box2d/id.h>
#include <box2d/constants.h>

// Standard lib dependencies
#include <cstdint>
#include <string>
#include <array>
#include <future>
#include <functional>

// Forward declaration(s)
struct XMLNode;
class CSprite;
class asIScriptFunction;

class CPhysicsWorld2D
{
public:

    // A contact signal: the two sprites whose shapes began or ended touching.
    // A sensor's sprite comes first.
    typedef std::function<void( CSprite & spriteA, CSprite & spriteB )> ContactSignal;

    // Constructor
    CPhysicsWorld2D();

    // Destructor
    ~CPhysicsWorld2D();

    // A world owns its Box2D world, so it can't be copied
    CPhysicsWorld2D( const CPhysicsWorld2D & ) = delete;
    CPhysicsWorld2D & operator=( const CPhysicsWorld2D & ) = delete;

    // Create the Box2D world from the world's <physics2d> XML. Context names
    // the world in the load errors.
    void loadFromXML( const XMLNode & xmlNode, const std::string & context );

    // Get the Box2D world
    b2WorldId getWorldId() const;

    // Run one step for every step time that passed, at most MAX_STEPS_PER_FRAME
    void fixedTimeStep();

    // Run one step of the frame's time
    void variableTimeStep();

    // Set the steps per second of the fixed step
    void setFPS( float fps );

    // Get the fraction of a fixed step left over after the last fixedTimeStep(),
    // 0 to 1, for smoothing. A variable step sets it to 1.
    float getTimeRatio() const;

    // Set-Get the activity of the world. An inactive world doesn't step.
    void setActive( bool value );
    bool isActive() const;

    // Get the pixels per meter
    float getPixelsPerMeter() const;

    // Get the Box2D sub step count
    int getSubStepCount() const;

    // Get the number of steps run. A body records it when it moves.
    uint32_t getStepCount() const;

    // Is the world sending contact events. Its manager won't free it, and it
    // won't step, until they're sent.
    bool isSendingEvents() const;

    // Set the C++ begin and end contact signals. An empty function clears one.
    // They run after each step, before the world's contact scripts.
    void setBeginContactSignal( ContactSignal signal );
    void setEndContactSignal( ContactSignal signal );

private:

    // Run one Box2D step, give each body that moved its new pose, then send
    // the contact events
    void step( float seconds );

    // Send the step's contact and sensor events to the signals and scripts
    void sendContactEvents();

    // Send one contact to a signal and a script function
    void sendContact( const ContactSignal & signal, asIScriptFunction * pFunc, b2ShapeId shapeIdA, b2ShapeId shapeIdB );

    // Load a contact listener's group and script, and resolve its function
    asIScriptFunction * loadListenerFromXML( const XMLNode & listenerXMLNode, const std::string & context );

    // Box2D task callbacks that run a threaded world's solver tasks on the
    // thread pool. The step runs in the update, before rendering uses the pool.
    static void * EnqueueTask( void ( *pTask )( void * ), void * pTaskContext, void * pUserContext );
    static void FinishTask( void * pUserTask, void * pUserContext );

private:

    // The most fixed steps one frame runs, so a long stall can't make the
    // simulation fall further behind
    static constexpr int MAX_STEPS_PER_FRAME = 5;

    // The Box2D world
    b2WorldId m_worldId;

    // If we're actively running simulations
    bool m_active;

    // Time toward the next fixed step, in milliseconds
    double m_timer;

    // The time of one fixed step, in milliseconds and seconds
    double m_stepTime;
    float m_stepTimeSec;

    // The fraction of a step left over after the last fixed step
    float m_timeRatio;

    // The Box2D sub step count
    int m_subStepCount;

    // The number of steps run
    uint32_t m_stepCount;

    // Pixels per meter
    float m_pixelsPerMeter;

    // The contact signals and the contact script functions, or null. The
    // world holds a reference to each function.
    ContactSignal m_beginContactSignal;
    ContactSignal m_endContactSignal;
    asIScriptFunction * m_pBeginContactFunc;
    asIScriptFunction * m_pEndContactFunc;

    // Set while a step runs and its contact events are sent
    bool m_stepping;

    // The tasks of the step running now. Box2D enqueues at most B2_MAX_TASKS per step.
    std::array<std::future<void>, B2_MAX_TASKS> m_taskArray;
    int m_taskCount;
};

#endif
