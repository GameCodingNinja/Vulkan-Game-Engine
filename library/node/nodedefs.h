
//
//  FILE:  nodedefs.h
//  DESC:  Node system definitions
//

#pragma once

// Standard lib dependencies
#include <cstdint>

// Default values
constexpr uint8_t defs_DEFAULT_NODE_ID = 0;
constexpr int16_t defs_DEFAULT_ID = -1;

// Node type
enum class ENodeType : uint8_t
{
    _NULL_ = 0,
    OBJECT,
    SPRITE,
    UI_CONTROL,
};

// UI control subtype (for in-game UI controls attached to sprites, e.g., health bars)
enum class ENodeControlType : uint8_t
{
    _NULL_ = 0,
    METER,
    PROGRESS_BAR,
};
