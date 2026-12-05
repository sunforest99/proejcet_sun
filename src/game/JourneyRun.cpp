#include "JourneyRun.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>

namespace game
{
namespace
{
constexpr const char* kOutcomeIds[]{
    "reached_boundary", "timed_out", "hull_lost", "population_lost",
    "rebellion", "bankruptcy", "stranded"};

struct StockField
{
  const char* key;
  float SupplyStock::*member;
};

constexpr StockField kFields[]{
    {"fuel", &SupplyStock::fuel}, {"crude_oil", &SupplyStock::crude_oil},
    {"food", &SupplyStock::food}, {"water", &SupplyStock::water},
    {"scrap", &SupplyStock::scrap}, {"metal", &SupplyStock::metal},
    {"parts", &SupplyStock::parts}, {"shells", &SupplyStock::shells},
    {"wood", &SupplyStock::wood}, {"medicine", &SupplyStock::medicine},
    {"money", &SupplyStock::money}, {"fiber", &SupplyStock::fiber},
    {"glass", &SupplyStock::glass}};

bool ValidState(const JourneyRunState& state)
{
  if (state.leg < 1 || state.started_at < 0 ||
      state.started_at > JourneyClockMinutes(std::numeric_limits<int>::max(), 359))
    return false;
  if (!state.result) return true;
  const auto& result = *state.result;
  if (JourneyOutcomeId(result.outcome).empty() || result.leg != state.leg ||
      result.elapsed_minutes < 0 ||
      result.elapsed_minutes > JourneyClockMinutes(std::numeric_limits<int>::max(), 359) - state.started_at)
    return false;
  if (result.outcome == JourneyOutcome::TimedOut)
    return result.elapsed_minutes >= JourneyRun::kTimeLimitMinutes;
  return result.elapsed_minutes < JourneyRun::kTimeLimitMinutes ||
         (result.outcome == JourneyOutcome::ReachedBoundary &&
          result.elapsed_minutes == JourneyRun::kTimeLimitMinutes);
}

bool ReadFloat(const Json::Value& data, float& value)
{
  if (!data.isNumeric()) return false;
  value = data.asFloat();
  return std::isfinite(value);
}

std::optional<JourneyResult> ReadResult(const Json::Value& data)
{
  if (!data.isObject() || !data["outcome"].isString() ||
      !data["leg"].isInt() || !data["elapsed_minutes"].isInt64() ||
      !data["residents"].isInt() || !data["hull_damage"].isInt() ||
      !data["stock"].isObject())
    return {};

  const auto outcome = data["outcome"].asString();
  const auto entry = std::find(std::begin(kOutcomeIds), std::end(kOutcomeIds), outcome);
  if (entry == std::end(kOutcomeIds)) return {};

  JourneyResult result{
      static_cast<JourneyOutcome>(entry - std::begin(kOutcomeIds)),
      data["leg"].asInt(), data["elapsed_minutes"].asInt64(), {}};
  auto& sample = result.sample;
  sample.residents = data["residents"].asInt();
  sample.hull_damage = data["hull_damage"].asInt();
  if (data.isMember("module_damage") && !data["module_damage"].isInt()) return std::nullopt;
  sample.module_damage = data.get("module_damage", 0).asInt();
  if (sample.module_damage < 0) return std::nullopt;
  if (sample.residents < 0 || sample.hull_damage < 0 ||
      !ReadFloat(data["distance_km"], sample.distance_km) ||
      sample.distance_km < 0.f ||
      !ReadFloat(data["cumulative_net"], sample.cumulative_net))
    return {};

  for (const auto& [key, member] : kFields)
    if (!ReadFloat(data["stock"][key], sample.stock.*member) ||
        (member != &SupplyStock::money && sample.stock.*member < 0.f))
      return {};
  return result;
}
}  // namespace

bool JourneyRun::Observe(int day, int minute, bool reached_boundary,
                         const JourneySample& sample, std::optional<JourneyOutcome> failure)
{
  if (state_.result) return false;
  const auto elapsed = std::max<std::int64_t>(0, JourneyClockMinutes(day, minute) - state_.started_at);
  if (reached_boundary && elapsed <= kTimeLimitMinutes)
    state_.result = JourneyResult{JourneyOutcome::ReachedBoundary, state_.leg, elapsed, sample};
  else if (elapsed >= kTimeLimitMinutes)
    state_.result = JourneyResult{JourneyOutcome::TimedOut, state_.leg, elapsed, sample};
  else if (failure && *failure != JourneyOutcome::ReachedBoundary && *failure != JourneyOutcome::TimedOut)
    state_.result = JourneyResult{*failure, state_.leg, elapsed, sample};
  return state_.result.has_value();
}

bool JourneyRun::Continue()
{
  if (!state_.result || state_.result->outcome != JourneyOutcome::ReachedBoundary ||
      state_.leg == std::numeric_limits<int>::max())
    return false;
  state_.started_at += state_.result->elapsed_minutes;
  ++state_.leg;
  state_.result.reset();
  return true;
}

bool JourneyRun::Restore(const JourneyRunState& state)
{
  if (!ValidState(state)) return false;
  state_ = state;
  return true;
}

std::string_view JourneyOutcomeId(JourneyOutcome outcome)
{
  const auto index = static_cast<unsigned>(outcome);
  return index < std::size(kOutcomeIds) ? kOutcomeIds[index] : "";
}

Json::Value JourneyResultData(const JourneyResult& result)
{
  Json::Value data(Json::objectValue);
  data["outcome"] = std::string(JourneyOutcomeId(result.outcome));
  data["leg"] = result.leg;
  data["elapsed_minutes"] = Json::Int64(result.elapsed_minutes);
  data["distance_km"] = result.sample.distance_km;
  data["residents"] = result.sample.residents;
  data["cumulative_net"] = result.sample.cumulative_net;
  data["hull_damage"] = result.sample.hull_damage;
  data["module_damage"] = result.sample.module_damage;
  for (const auto& [key, member] : kFields)
    data["stock"][key] = result.sample.stock.*member;
  return data;
}

Json::Value JourneyRunData(const JourneyRunState& state)
{
  Json::Value data(Json::objectValue);
  data["leg"] = state.leg;
  data["started_at"] = Json::Int64(state.started_at);
  if (state.result) data["result"] = JourneyResultData(*state.result);
  return data;
}

std::optional<JourneyRunState> ReadJourneyRunData(const Json::Value& data)
{
  if (!data.isObject() || !data["leg"].isInt() || !data["started_at"].isInt64())
    return {};
  JourneyRunState state{data["leg"].asInt(), data["started_at"].asInt64(), {}};
  if (data.isMember("result"))
  {
    state.result = ReadResult(data["result"]);
    if (!state.result) return {};
  }
  return ValidState(state) ? std::optional{state} : std::nullopt;
}

bool AppendJourneyEvent(const std::filesystem::path& path, std::uint32_t seed,
                        int day, int minute, std::string_view event, const Json::Value& details)
{
  Json::Value record(Json::objectValue);
  record["seed"] = Json::UInt(seed);
  record["day"] = day;
  record["minute"] = minute;
  record["event"] = std::string(event);
  if (!details.isNull()) record["details"] = details;
  Json::StreamWriterBuilder writer;
  writer["indentation"] = "";
  std::ofstream output(path, std::ios::binary | std::ios::app);
  output << Json::writeString(writer, record) << '\n';
  output.close();
  return static_cast<bool>(output);
}
}  // namespace game
