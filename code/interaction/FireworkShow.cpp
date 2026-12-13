#include "FireworkShow.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <map>
#include <stdexcept>

namespace fw {
struct FireworkShow::Impl {
    struct Cue { double at; FireworkConfig config; };
    std::vector<Cue> cues;
    double elapsed = 0;
    std::size_t next = 0;
};
FireworkShow::FireworkShow() : impl_(std::make_unique<Impl>()) {}
FireworkShow::~FireworkShow() = default;
void FireworkShow::load(const char* path) {
    static const std::map<std::string, FireworkType> shapes{
        {"sphere",FireworkType::Sphere},{"heart",FireworkType::Heart},
        {"ring",FireworkType::Ring},{"willow",FireworkType::Willow},{"spiral",FireworkType::Spiral}};
    std::ifstream input(path);
    if (!input) throw std::runtime_error(path);
    const auto json = nlohmann::json::parse(input);
    const auto& cues = json.at("cues");
    if (!cues.is_array() || cues.empty()) throw std::invalid_argument("empty show");
    Impl loaded;
    auto vec = [](const nlohmann::json& a) {
        if (!a.is_array() || a.size()!=3) throw std::invalid_argument("expected vec3");
        return glm::vec3(a.at(0).get<float>(),a.at(1).get<float>(),a.at(2).get<float>());
    };
    for (const auto& cue : cues) {
        double at = cue.at("time").get<double>();
        FireworkConfig c;
        c.type = shapes.at(cue.at("type").get<std::string>());
        c.origin = vec(cue.at("origin"));
        c.color = vec(cue.at("color"));
        c.count = cue.value("count", c.count);
        c.speed = cue.value("speed", c.speed);
        c.height = cue.value("height", c.height);
        c.secondary = cue.value("secondary", false);
        if (at<0 || (!loaded.cues.empty() && at<loaded.cues.back().at)
            || c.count<=0 || c.speed<=0 || c.height<=0)
            throw std::invalid_argument("invalid cue or time order");
        loaded.cues.push_back({at,c});
    }
    *impl_ = std::move(loaded);
}
std::vector<FireworkConfig> FireworkShow::update(float dt) {
    if (dt<0) throw std::invalid_argument("negative dt");
    impl_->elapsed += dt;
    std::vector<FireworkConfig> out;
    while (impl_->next < impl_->cues.size() && impl_->cues[impl_->next].at <= impl_->elapsed)
        out.push_back(impl_->cues[impl_->next++].config);
    return out;
}
void FireworkShow::reset() { impl_->elapsed = 0; impl_->next = 0; }
}
