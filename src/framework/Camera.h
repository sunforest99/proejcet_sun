#ifndef CAMERA_H_
#define CAMERA_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/View.hpp>
#include <SFML/System/Vector2.hpp>

#include "Viewport.h"

namespace framework
{
class Camera
{
 public:
  explicit Camera(sf::FloatRect area) : view_(area) {}

  void Follow(sf::Vector2f position) { view_.setCenter(position); }

  void Zoom(float factor) { view_.zoom(factor); }

  void Apply(sf::RenderTarget& target) const
  {
    auto fitted = view_;
    fitted.setViewport(FitViewport(view_.getSize(), target.getSize()));
    target.setView(fitted);
  }

 private:
  sf::View view_;
};
}  // namespace framework

#endif
