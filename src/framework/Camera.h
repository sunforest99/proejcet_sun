#ifndef CAMERA_H_
#define CAMERA_H_

#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/View.hpp>

namespace framework
{
class Camera
{
 public:
  explicit Camera(sf::FloatRect area) : view_(area) {}

  void follow(sf::Vector2f position) { view_.setCenter(position); }

  void zoom(float factor) { view_.zoom(factor); }

  void apply(sf::RenderTarget& target) const { target.setView(view_); }

 private:
  sf::View view_;
};
}  // namespace framework

#endif
