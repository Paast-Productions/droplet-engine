// Any files that are not frequently changed and are used across multiple source files can be included in a precompiled header (PCH) to speed up compilation times. 
// This file serves as a precompiled header for the project, including commonly used headers and external libraries.

#pragma once

// ALWAYS FIRST INCLUDE
#include <Debug/TracyTrackedAlloc.hpp>
#include <core/GlobalDefs.hpp>

// C++ library headers
#include <algorithm>
#include <bitset>
#include <complex>
#include <deque>
#include <exception>
#include <fstream>
#include <functional>
#include <iomanip>
#include <ios>
#include <iosfwd>
#include <iostream>
#include <istream>
#include <iterator>
#include <limits>
#include <list>
#include <locale>
#include <map>
#include <memory>
#include <new>
#include <numeric>
#include <ostream>
#include <queue>
#include <set>
#include <sstream>
#include <stack>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <typeinfo>
#include <utility>
#include <valarray>
#include <vector>

// C++11
#include <array>
#include <atomic>
#include <chrono>
#include <codecvt>
#include <condition_variable>
#include <forward_list>
#include <future>
#include <initializer_list>
#include <mutex>
#include <random>
#include <ratio>
#include <regex>
#include <scoped_allocator>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>

// C++14
#include <shared_mutex>

// C++17
#include <any>
#include <charconv>
#include <execution>
#include <filesystem>
#include <memory_resource>
#include <optional>
#include <string_view>
#include <variant>

// C++20
#include <barrier>
#include <bit>
#include <compare>
#include <concepts>
#include <coroutine>
#include <format>
#include <latch>
#include <numbers>
#include <ranges>
#include <semaphore>
#include <source_location>
#include <span>
#include <stop_token>
#include <syncstream>
#include <version>

// C++23
#include <expected>
#include <generator>
#include <mdspan>
#include <print>
#include <spanstream>
#include <stacktrace>
#include <stdfloat>

// "C++ headers for C library facilities"
#include <cassert>
#include <cctype>
#include <cerrno>
#include <cfloat>
#include <climits>
#include <clocale>
#include <cmath>
#include <csetjmp>
#include <csignal>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <cwctype>

// "C++ headers for C library facilities" - C++11
#include <cfenv>
#include <cinttypes>
#include <cstdint>
#include <cuchar>

// Externals
#include <bvh/v2/vec.h>
#include <bvh/v2/default_builder.h>
#include <bvh/v2/executor.h>
#include <bvh/v2/stack.h>
#include <bvh/v2/bvh.h>
#include <bvh/v2/node.h>
#include <bvh/v2/tri.h>
#include <json/json.hpp>
#include <glm/glm.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <tracy/public/tracy/Tracy.hpp>
#include <Jolt/Jolt.h>
JPH_SUPPRESS_WARNING_PUSH
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
JPH_SUPPRESS_WARNING_POP

// Engine
#include <core/IoManager.hpp>
#include <core/StringUtils.hpp>
#include <core/ThreadPool.hpp>
#include <core/ThreadSafeQueue.hpp>
#include <Debug/Logger.hpp>
#include <Editor/DragDropFields.hpp>
#include <Editor/ImGuiUtils.hpp>
#include <Engine/EngineFlags.hpp>
#include <math/Bezier.hpp>
#include <math/Curves.hpp>
#include <math/EasingFunctions.hpp>
#include <math/bounds/AABB.hpp>
#include <math/bounds/Frustum.hpp>
#include <math/bounds/OBB.hpp>
#include <math/bounds/Plane.hpp>
#include <math/bounds/Ray.hpp>
#include <math/bounds/Sphere.hpp>
#include <math/bounds/Intersection.hpp>
#include <math/bounds/Conversion.hpp>
#include <resource/GuidUtils.hpp>
#include <resource/ResourceHandle.hpp>
