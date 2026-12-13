#include <algorithm>

#include "ColorEffect.h"

namespace fw {
void updateColor(Particle& spark, const RenderSettings& settings) {
        spark.alpha = (spark.lifetime - spark.age) / spark.lifetime;
        spark.alpha = std::clamp(spark.alpha, 0.f, 1.f);
        if(settings.twinkle){
            spark.brightness *= 1.0f + std::sin(10.f * spark.age);
        }

        if(settings.gradient){
            const float t = spark.age / spark.lifetime;

            int seg = (int)(t * 20);
            auto chg = 0.5f - std::abs((t - seg * 0.05f) * 20.f - 0.5f);
            spark.color[0] += (1 - ((seg & 1) << 1)) * chg;
            spark.color[1] += (1 - (((seg + 10) & 1) << 1)) * chg;
            spark.color[2] += (1 - (((seg + 5) & 1) << 1)) * chg;

            spark.color[0] = std::clamp(spark.color[0], 0.f, 1.f);
            spark.color[1] = std::clamp(spark.color[1], 0.f, 1.f);
            spark.color[2] = std::clamp(spark.color[2], 0.f, 1.f);
        }
    }
}