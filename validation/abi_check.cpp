#include "scene3d.h"
#include <cstddef>
#include <type_traits>
static_assert(sizeof(doom3d::Uniforms)==448);
static_assert(offsetof(doom3d::Uniforms,equipmentVision)==432);
static_assert(sizeof(doom3d::Vertex)==64);
static_assert(std::is_same_v<decltype(doom3d::Settings::solarDazzleIntensity),float>);
static_assert(std::is_same_v<decltype(doom3d::Settings::solarReflectedGlare),int>);
static_assert(std::is_same_v<decltype(doom3d::Settings::solarReflectionIntensity),float>);
