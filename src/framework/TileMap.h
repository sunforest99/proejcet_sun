#ifndef FRAMEWORK_TILE_MAP_H_
#define FRAMEWORK_TILE_MAP_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

#include <filesystem>
#include <vector>

namespace sf
{
class RenderTarget;
}

namespace framework
{
class TileMap
{
 public:
  [[nodiscard]] static TileMap Load(const std::filesystem::path& path, float tile_size);
  void Draw(sf::RenderTarget& target) const;

  [[nodiscard]] sf::Vector2f WorldSize() const { return world_size_; }
  [[nodiscard]] sf::Vector2f Spawn() const { return spawn_; }
  [[nodiscard]] const std::vector<sf::Vector2f>& Checkpoints() const { return checkpoints_; }
  [[nodiscard]] const std::vector<sf::FloatRect>& Solids() const { return solids_; }

 private:
  sf::Vector2f world_size_{};
  sf::Vector2f spawn_{};
  std::vector<sf::Vector2f> checkpoints_;
  std::vector<sf::FloatRect> solids_;
};
}  // namespace framework

#endif
