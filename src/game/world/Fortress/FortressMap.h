// FortressMap은 시작 성채 타일을 로컬 좌표에 두고 전달받은 변환으로 그린다.
#ifndef GAME_FORTRESS_MAP_H_
#define GAME_FORTRESS_MAP_H_

#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/System/Vector2.hpp>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "FortressSystems.h"
#include "game/world/TileGrid.h"

namespace sf
{
class RenderTarget;                         // 창이나 렌더 텍스처에 그리기 위한 SFML 렌더 대상 타입이다.
class Texture;                              // 그리기에 쓰는 SFML 텍스처 타입의 이름만 미리 알린다.
}  // namespace sf

namespace game
{
struct ModuleAnimation                      // 모듈 스프라이트 시트를 읽기 위한 메타데이터다. frame_size와 footprint는 픽셀 단위다.
{
  const sf::Texture* sheet;                 // 캐시에서 가져온 애니메이션 시트다. 모듈을 그릴 때 이 이미지에서 현재 프레임을 잘라 쓴다.
  sf::Vector2i frame_size;                  // 재생 시간에 해당하는 텍스처 프레임 선택이 시트에서 현재 프레임 사각형을 계산하는 데 사용한다.
  int columns;                              // 재생 시간에 해당하는 텍스처 프레임 선택이 프레임 인덱스를 시트의 열과 행으로 나눌 때 쓴다.
  int frame_count;                          // 재생 시간에 해당하는 텍스처 프레임 선택에서 마지막 프레임 이후 반복 위치를 계산한다.
  int fps;                                  // 재생 시간에 해당하는 텍스처 프레임 선택이 재생 시간을 프레임 번호로 바꾸는 데 사용한다.
  sf::IntRect footprint;                    // 화면 그리기가 애니메이션 그림의 기준 영역을 설치한 타일 크기에 맞추는 데 사용한다.

  [[nodiscard]] sf::IntRect FrameAt(double seconds) const;  // 재생 시간에 해당하는 텍스처 프레임 선택.
};

struct FortressArt                          // 렌더링에 필요한 아틀라스 참조, 모듈별 애니메이션과 재생 시간(초)을 묶는다.
{
  const sf::Texture& hull;                  // 화면 그리기가 선체 타일을 그릴 때 사용한다.
  const sf::Texture& modules;               // 화면 그리기가 정적 모듈 이미지를 그릴 때 사용한다.
  std::map<std::string, ModuleAnimation> animations;  // 모듈 ID를 기준으로 애니메이션 시트와 프레임 크기를 찾는다.
  double animation_time = 0.0;               // 프레임 갱신이 진행하고 화면 그리기가 재생 시간에 해당하는 텍스처 프레임 선택에 넘긴다.
};

class FortressMap                           // 선체의 기본 격자와 모듈을 관리하고 건설 변경이 연결성과 층 이동에 미치는 영향을 검사한다.
{
 public:
  static constexpr sf::Vector2i kSize{6, 5};  // 크기.

  struct Module                             // 모듈 하나의 배치 상태다. cell은 로컬 타일 좌표, spec은 카탈로그 항목, hp는 현재 내구도다.
                                            // flip은 이미지를 가로 반전해서 그릴지 결정한다.
  {
    sf::Vector2i cell;                      // 설치 좌표다. 클릭한 칸에 걸쳐 있는 모듈의 인덱스 조회가 클릭한 타일을 찾고 화면 그리기가 배치 위치를 계산한다.
    const ModuleSpec* spec;                 // 입구에서 걸어갈 수 있는 칸 탐색, 설치 영역의 겹침·접촉·접근성 확인, 화면 그리기가 모듈의 크기와 장착 조건, 이미지를 읽는다.
    int hp;                                 // 입구에서 걸어갈 수 있는 칸 탐색과 사용 가능한 설치 모듈의 정의 목록 생성에서 파손 모듈을 판별할 때 사용한다.
    std::size_t instance_id;
    bool flip;                              // 화면 그리기에서 모듈 그림의 가로 반전을 결정한다.
  };

  FortressMap();                            // 선체의 초기 벽과 층 구조를 구성한다.
  [[nodiscard]] static const FortressMap& Haejin();  // 예시 목록에서 시작 성채인 해진 조회.
  [[nodiscard]] static const std::vector<FortressMap>& Examples();  // 성채 예시 배치 목록 읽기.
  [[nodiscard]] sf::FloatRect VisualBounds() const;  // 블록과 모듈을 모두 포함한 그리기 범위 계산.
  [[nodiscard]] const std::string& Name() const { return name_; }  // 예시 성채 이름 조회.
  [[nodiscard]] float ReferenceMass() const { return reference_mass_; }  // 예시 배치에 기록된 기준 질량 조회.
  [[nodiscard]] int Residents() const { return residents_; }  // 예시 성채의 기준 주민 수 조회.
  [[nodiscard]] int DeckCount() const       // 현재 성채의 층 수 조회.
  {
    return static_cast<int>(decks_.size());
  }
  [[nodiscard]] int CabinWidth() const { return Size().x - 2; }  // 선실의 타일 너비 조회.
  [[nodiscard]] sf::Vector2i Size() const { return grid_.Size(); }  // 현재 객체의 크기 조회.
  [[nodiscard]] const TileGrid& Grid() const { return grid_; }  // 기본 타일 격자 조회.
  [[nodiscard]] std::string_view PlacementIssue(const ModuleSpec& spec,  // 설치 영역의 겹침·접촉·접근성 확인.
                                                sf::Vector2i cell) const;  // 타일 칸.
  void Install(const ModuleSpec& spec, sf::Vector2i cell, bool flip = false);  // 모듈의 배치 좌표와 초기 내구도 등록.
  bool Remove(sf::Vector2i cell);           // 선체 연결을 유지할 수 있으면 설치 모듈 제거.
  [[nodiscard]] std::optional<std::size_t> ModuleIndexAt(  // 클릭한 칸에 걸쳐 있는 모듈의 인덱스 조회.
      sf::Vector2i cell) const;             // 타일 칸.
  [[nodiscard]] const std::vector<Module>& Modules() const { return modules_; }
  int DamageExposedModule(int damage, bool& destroyed);
  void RepairModule(std::size_t index, int hp);
  [[nodiscard]] int HullBlockCount() const { return HullBlocks(); }
  [[nodiscard]] bool Has(std::string_view id) const;  // 해당 ID를 가진 가동 가능한 모듈이 있는지 확인.
  [[nodiscard]] std::vector<const ModuleSpec*> Specs() const;  // 사용 가능한 설치 모듈의 정의 목록 생성.
  [[nodiscard]] float DryMass() const;      // 화물을 제외한 선체와 모듈 질량 계산.
  [[nodiscard]] bool DeckReachable(int deck) const;  // 입구에서 해당 층에 닿을 수 있는지 확인.
  [[nodiscard]] int ReachableDecks() const;  // 입구에서 접근 가능한 층 수 계산.
  [[nodiscard]] std::vector<bool> ModuleAccessibility() const;  // 각 설치 모듈에 사람이 접근할 수 있는지 계산.
  [[nodiscard]] std::string_view DeckAdditionIssue() const;  // 층 추가를 막는 공간·지붕 상태 확인.
  void AddDeck();                           // 성채 위에 층 추가.
  [[nodiscard]] std::string_view HullEditIssue(sf::Vector2i cell,  // 선체 편집을 막는 구조·자원 조건 확인.
                                               bool place) const;  // 배치 여부.
  void EditHull(sf::Vector2i cell, bool place);  // 선체 블록을 배치 또는 제거.
  std::string_view PlacePlatform(sf::Vector2i first, sf::Vector2i last);  // 수평 발판을 배치할 수 있는지 확인하고 블록 추가.
  bool DamageHull(sf::Vector2i cell);       // 선체 블록을 파손 상태로 변경.
  int RestoreBreaches();                    // 비어 있는 파손 위치에 선체 블록 복구.
  [[nodiscard]] bool IsBreach(sf::Vector2i cell) const;  // 좌표가 파손 기록에 있는지 확인.
  void DrawInteriorMotion(sf::RenderTarget& target, sf::RenderStates states,
                          float shake, double seconds) const;
  void Draw(sf::RenderTarget& target, sf::RenderStates states,  // 선체와 설치한 모듈을 전달받은 위치에 그린다.
            const FortressArt& art, bool show_axles = false) const;  // 그리기에 사용할 이미지 자료. 표시 여부 바퀴 차축.

 private:
  friend class JourneySave;
  friend class TestScene;
  explicit FortressMap(const std::vector<sf::Vector2i>& decks);  // 선체의 초기 벽과 층 구조를 구성한다.
  [[nodiscard]] bool InRoom(sf::Vector2i cell) const;  // 좌표가 성채 층 내부에 있는지 확인.
  [[nodiscard]] bool DeckReachable(int deck, const TileGrid& access) const;
  [[nodiscard]] std::vector<bool> ModuleAccessibility(const TileGrid& hull) const;
  [[nodiscard]] TileGrid AccessMap(const TileGrid& hull) const;  // 입구에서 걸어갈 수 있는 칸 탐색.
  [[nodiscard]] bool HullConnected(const TileGrid& grid) const;  // 선체의 모든 블록이 기준 부분에 연결되는지 확인.
  [[nodiscard]] bool SupportsModule(sf::Vector2i cell) const;  // 블록이 모듈의 설치 지지점인지 확인.
  [[nodiscard]] bool HasCoreContact(sf::IntRect area,  // 배치 영역이 기본 선체와 면을 공유하는지 확인.
                                    std::optional<sf::Vector2i> ignored) const;  // 검사에서 제외한.
  [[nodiscard]] std::vector<bool> ConnectedConstruction(  // 선체와 면을 맞댄 건설물의 연결 상태 탐색.
      std::optional<std::size_t> ignored_module = {},  // 검사에서 제외한 모듈.
      std::optional<sf::Vector2i> ignored_block = {}) const;  // 검사에서 제외한 선체 블록.
  [[nodiscard]] bool WouldDetach(std::optional<std::size_t> module,  // 편집하면 기존 건설물이 끊기는지 확인.
                                 std::optional<sf::Vector2i> block) const;  // 선체 블록.
  [[nodiscard]] bool HasAttachment(sf::IntRect area) const;  // 배치 영역이 성채에 붙는지 확인.
  [[nodiscard]] bool HasBlock(sf::Vector2i cell) const;  // 타일에 선체 블록이 있는지 확인.

  TileGrid grid_{kSize};                    // grid_는 기본 선체의 타일, decks_는 층마다 왼쪽 경계와 오른쪽 경계의 열 번호다.
                                            // breaches_는 파손 위치, extension_blocks_는 기본 격자 밖에 놓인 블록을 보관한다.
                                            // 선체 블록을 배치 또는 제거와 선체 블록을 파손 상태로 변경이 변경하며 충돌, 경로, 렌더링 함수가 읽는다.
  std::size_t next_module_id_ = 0;
  std::vector<Module> modules_;             // 모듈의 배치 좌표와 초기 내구도 등록과 선체 연결을 유지할 수 있으면 설치 모듈 제거가 변경하며 화면 그리기, 사용 가능한 설치 모듈의 정의 목록 생성, 접근성 계산에서 사용한다.
  std::vector<sf::Vector2i> decks_;         // 성채 위에 층 추가가 확장하고 입구에서 해당 층에 닿을 수 있는지 확인과 좌표가 성채 층 내부에 있는지 확인이 층 경계를 읽는다.
  std::vector<sf::Vector2i> breaches_;      // 선체 블록을 파손 상태로 변경이 기록하고 좌표가 파손 기록에 있는지 확인과 비어 있는 파손 위치에 선체 블록 복구가 읽는다.
  std::vector<sf::Vector2i> extension_blocks_;  // 선체 블록을 배치 또는 제거와 수평 발판을 배치할 수 있는지 확인하고 블록 추가가 변경하며 선체 연결 검사와 화면 그리기가 읽는다.
  std::string example_id_;                  // 성채 예시 목록이 설정하고 예시 목록에서 시작 성채인 해진 조회가 시작 배치를 조회하는 데 사용한다.
  std::string name_;                        // 성채 예시 목록이 설정하고 성장 화면 그리기가 예시 성채 이름 조회으로 표시한다.
  float reference_mass_ = 0.f;              // 예시 배치에 적힌 기준 질량이다. reference_hull_blocks_는 선체의 건조 질량을 계산하는 기준 블록 수다.
                                            // 성채 예시 목록이 읽고 성장 화면 그리기가 예시 배치에 기록된 기준 질량 조회로 표시한다.
  int residents_ = 0;                       // 성채 예시 목록에서 읽은 기준 인구이며 성장 화면 그리기의 상세 화면이 사용한다.
  int reference_hull_blocks_ = 0;           // 성채 예시 목록에서 기록하고 화물을 제외한 선체와 모듈 질량 계산이 선체 블록 질량 비율을 구할 때 사용한다.
  int HullBlocks() const;                   // 선체 블록 수 계산.
};
}  // namespace game

#endif
