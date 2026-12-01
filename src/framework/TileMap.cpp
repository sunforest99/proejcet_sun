#include "TileMap.h"

#include <spdlog/spdlog.h>

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>

namespace framework
{
TileMap TileMap::Load(const std::filesystem::path& path, float tile_size)  // 문자 레벨을 읽어 벽, 시작점과 체크포인트를 구성한다.
{
  if (!std::isfinite(tile_size) || tile_size <= 0.f)
    throw std::invalid_argument("Tile size must be positive");

  std::ifstream file(path);                 // 파일이며 다음 처리 조건을 판단할 때 읽는다.
  const std::string name = path.u8string();  // 이름이며 다음 처리 조건을 판단할 때 읽는다.
  if (!file) throw std::runtime_error("Could not open map " + name);

  TileMap map;                              // 지도 또는 타일 배치이며 호출 결과를 만드는 데 쓴다.
  bool has_spawn = false;                   // 시작 위치이며 다음 처리 조건을 판단할 때 읽는다.
  std::size_t width = 0;                    // 너비이며 다음 처리 조건을 판단할 때 읽는다.
  std::size_t row = 0;                      // 타일 행이며 다음 처리 조건을 판단할 때 읽는다.
  std::string line;                         // 파일에서 읽은 한 줄이며 다음 처리 조건을 판단할 때 읽는다.
  while (std::getline(file, line))
  {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (row == 0) width = line.size();
    const auto location = name + ":" + std::to_string(row + 1);  // 오류를 보고할 위치.
    if (width == 0 || line.size() != width)
      throw std::runtime_error(location + " has an inconsistent row width");

    for (std::size_t column = 0; column < width; ++column)  // 타일 열.
    {
      const sf::Vector2f position(static_cast<float>(column) * tile_size,  // 위치.
                                  static_cast<float>(row) * tile_size);
      switch (line[column])
      {
        case '.':
          break;
        case '#':
          map.solids_.emplace_back(position,
                                   sf::Vector2f(tile_size, tile_size));
          break;
        case 'C':
          map.checkpoints_.push_back(position);
          break;
        case 'P':
          if (has_spawn)
            throw std::runtime_error(location + " has a second player spawn");
          has_spawn = true;
          map.spawn_ = position;
          break;
        default:
          throw std::runtime_error(location + " contains an unknown tile");
      }
    }
    ++row;
  }

  if (file.bad()) throw std::runtime_error("Could not read map " + name);
  if (!has_spawn) throw std::runtime_error("Map has no player spawn: " + name);
  map.world_size_ = {static_cast<float>(width) * tile_size,
                     static_cast<float>(row) * tile_size};
  spdlog::debug("Map loaded: {} ({}x{} tiles, {} checkpoints)", name, width,
                row, map.checkpoints_.size());
  return map;
}

void TileMap::Draw(sf::RenderTarget& target) const  // 맵의 벽을 그린다.
{
  sf::RectangleShape tile;                  // 타일.
  tile.setFillColor(sf::Color(69, 92, 129));
  for (const auto& solid : solids_)         // 통과할 수 없는 충돌 사각형.
  {
    tile.setSize(solid.size);
    tile.setPosition(solid.position);
    target.draw(tile);
  }
}
}  // namespace framework
