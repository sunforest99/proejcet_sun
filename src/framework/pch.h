/*=====================================================================
 * pch.h | CMake가 미리 컴파일하는 공용 헤더 모음.
 * 표준 라이브러리, SFML, spdlog, 프레임워크 헤더를 묶는다.
 * CMake가 적용하므로 각 .cpp에서 pch.h를 직접 포함할 필요는 없다.
 *==================================================================== */

#ifndef PCH_H_
#define PCH_H_

// C++
// IWYU pragma: begin_keep
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <memory>
#include <string>
#include <utility>

// SFML
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <SFML/Network.hpp>
#include <SFML/System.hpp>
#include <SFML/Window.hpp>

// Logging
#include <spdlog/spdlog.h>

// Framework
#include "Audio.h"
#include "Button.h"
#include "Camera.h"
#include "Collider.h"
#include "Collision.h"
#include "Game.h"
#include "Input.h"
#include "Physics.h"
#include "Resources.h"
#include "SaveData.h"
#include "Scene.h"
#include "Sprite.h"
#include "SpriteAnimation.h"
#include "TileMap.h"
#include "Transform.h"
#include "TriggerTracker.h"
#include "UICamera.h"
#include "Viewport.h"
// IWYU pragma: end_keep

namespace Debug = spdlog;

#endif
