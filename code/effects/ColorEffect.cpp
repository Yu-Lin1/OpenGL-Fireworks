#include <algorithm>

#include "ColorEffect.h"

namespace fw {
    //fxy：我在这个函数中修改透明度、亮度和RGB。但因为只有当前值，实现效果与帧数相关
void updateColor(Particle& spark, const RenderSettings& settings) {
        if(spark.initialColor.x < 0.f) {
            spark.initialColor = spark.color;
        }

        if(spark.initialBrightness < 0.f) {
            spark.initialBrightness = spark.brightness;
        }

        // spark.alpha = (spark.lifetime - spark.age) / spark.lifetime;
        spark.alpha = std::clamp(spark.alpha, 0.f, 1.f);
        if(settings.twinkle){
            spark.brightness = spark.initialBrightness * ((std::sin(10.f * spark.age) + 1) * 0.5f + 0.5f);
        }
        else {
            spark.brightness = spark.initialBrightness;
        }

        if(settings.gradient){
            const float t = spark.age / spark.lifetime;

            spark.color.x = spark.initialColor.x * ((std::sin(4.f * spark.age) + 1) * 0.3f + 0.5f);
            spark.color.y = spark.initialColor.y * ((std::sin(10.f * spark.age) + 1) * 0.25f + 0.5f);
            spark.color.z = spark.initialColor.z * ((std::sin(7.f * spark.age) + 1) * 0.45f + 0.5f);
        }
        else {
            spark.color = spark.initialColor;
        }
    }
}