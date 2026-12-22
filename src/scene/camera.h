#pragma once
#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace scene {

// Turntable camera that circles a target point.
// Left drag orbits, right/middle drag pans, scroll zooms.
struct OrbitCamera {
    glm::vec3 target{0.0f};
    float yaw = glm::radians(35.0f);
    float pitch = glm::radians(20.0f);
    float distance = 4.0f;
    float fovY = glm::radians(40.0f);

    glm::vec3 position() const {
        glm::vec3 dir(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw));
        return target + dir * distance;
    }
    glm::mat4 view() const { return glm::lookAt(position(), target, glm::vec3(0, 1, 0)); }
    glm::mat4 projection(float aspect) const {
        return glm::perspective(fovY, aspect, distance * 0.01f, distance * 100.0f);
    }

    void orbit(float dx, float dy) {
        yaw -= dx * 0.008f;
        pitch = std::clamp(pitch + dy * 0.008f, -1.55f, 1.55f);
    }
    // Moves the target in the view plane; scaled so the model follows the cursor.
    void pan(float dx, float dy, float viewportHeight) {
        glm::mat4 v = view();
        glm::vec3 right(v[0][0], v[1][0], v[2][0]), up(v[0][1], v[1][1], v[2][1]);
        float unitsPerPixel = 2.0f * distance * std::tan(fovY * 0.5f) / std::max(viewportHeight, 1.0f);
        target += (-dx * right + dy * up) * unitsPerPixel;
    }
    void zoom(float wheel) { distance = std::clamp(distance * std::pow(0.88f, wheel), 0.01f, 1e5f); }

    // Fits a sphere (e.g. a model's bounds) in view.
    void frame(const glm::vec3& center, float radius) {
        target = center;
        distance = std::max(radius, 1e-3f) / std::sin(fovY * 0.5f) * 1.3f;
    }
};

}  // namespace scene
