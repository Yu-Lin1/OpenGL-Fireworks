#version 330 core

layout(location = 0) in vec2 aCorner;      // 四边形局部角点 [-1, 1]^2
layout(location = 1) in vec3 aPosition;    // 粒子世界空间中心位置
layout(location = 2) in float aSize;       // 粒子核心半径（米）
layout(location = 3) in vec3 aColor;       // 线性 RGB 颜色
layout(location = 4) in float aAlpha;      // 透明度 [0, 1]
layout(location = 5) in float aBrightness; // HDR 发光强度倍率
layout(location = 6) in float aKind;       // 粒子类别：0=火箭，1=火花，2=拖尾
layout(location = 7) in vec3 aVelocity;    // 世界空间速度（米/秒）

uniform mat4 uView;
uniform mat4 uProjection;
uniform float uViewportHeight;             // 当前视口高度（像素），用于远距最小尺寸保护

out vec2 vLocalPos;
out vec3 vColor;
out float vAlpha;
out float vBrightness;
out float vKind;
out float vStretch;                        // 沿运动方向的拉长倍数，1 表示圆形

void main() {
    // 按类别放大公告牌半径，为柔和径向光晕留出羽化空间
    float haloScale = (aKind < 0.5) ? 5.0 : ((aKind > 1.5) ? 2.6 : 3.2);

    // 根据相机空间深度计算屏幕最小像素半径，避免 90 米外远景粒子缩至亚像素而闪烁消失
    vec4 viewCenter = uView * vec4(aPosition, 1.0);
    float viewDepth = max(-viewCenter.z, 0.25);
    float projScale = max(abs(uProjection[1][1]), 0.5);
    float minPixelHalfSize = (aKind < 0.5) ? 3.8 : ((aKind > 1.5) ? 1.4 : 2.0);
    float minWorldRadius = (minPixelHalfSize * 2.0 * viewDepth) / (max(uViewportHeight, 1.0) * projScale);
    float radius = max(aSize * haloScale, minWorldRadius);

    // 直接从视图矩阵提取相机右轴与上轴构建公告牌（同时兼容正常相机与镜像反射相机）
    vec3 camRight = normalize(vec3(uView[0][0], uView[1][0], uView[2][0]));
    vec3 camUp    = normalize(vec3(uView[0][1], uView[1][1], uView[2][1]));

    // 运动拉丝：把速度投影到相机平面，沿该方向拉长公告牌，模拟快门时间内的运动模糊。
    // 中心向后平移，使粒子头部保持在真实位置，尾巴拖在身后。拖尾余烬本身不动，不拉长。
    float shutter = (aKind < 0.5) ? 0.02 : ((aKind > 1.5) ? 0.0 : 0.045);
    vec2 planar = vec2(dot(aVelocity, camRight), dot(aVelocity, camUp));
    float planarSpeed = length(planar);
    vec2 dir = planarSpeed > 1e-3 ? planar / planarSpeed : vec2(1.0, 0.0);
    float stretch = clamp(1.0 + planarSpeed * shutter / radius, 1.0, 4.5);
    vec3 axis = camRight * dir.x + camUp * dir.y;
    vec3 across = camUp * dir.x - camRight * dir.y;
    vec3 center = aPosition - axis * radius * (stretch - 1.0);
    vec3 worldPos = center + (axis * aCorner.x * stretch + across * aCorner.y) * radius;
    // 湖面 y=0：中心在水下整片裁掉，中心在水上则精确按世界 y=0 裁剪边缘
    gl_ClipDistance[0] = (aPosition.y < 0.0) ? aPosition.y : worldPos.y;
    gl_Position = uProjection * uView * vec4(worldPos, 1.0);

    vLocalPos = aCorner;
    vColor = aColor;
    vAlpha = aAlpha;
    vBrightness = aBrightness;
    vKind = aKind;
    vStretch = stretch;
}
