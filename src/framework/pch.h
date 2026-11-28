#ifndef PCH_H_
#define PCH_H_

// C++
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <string>
#include <memory>
#include <utility>

// SFML
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <SFML/Network.hpp>
#include <SFML/System.hpp>
#include <SFML/Window.hpp>

// Logging
#include <spdlog/spdlog.h>
namespace Debug = spdlog;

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

#endif
