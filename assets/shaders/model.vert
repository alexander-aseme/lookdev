// Shared by the reference and stylize shaders.
in vec3 aPosition;
in vec3 aNormal;
in vec2 aUV;

uniform mat4 uModel;         // object -> world (user transform x normalization x node)
uniform mat3 uNormalMatrix;
uniform mat4 uObject;        // object -> normalized model space (ignores the user transform)
uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out vec3 vObjPos;            // stable surface position, for object-space patterns
out vec3 vObjNormal;

void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorldPos = world.xyz;
    vNormal = uNormalMatrix * aNormal;
    vUV = aUV;
    vObjPos = (uObject * vec4(aPosition, 1.0)).xyz;
    vObjNormal = mat3(uObject) * aNormal;
    gl_Position = uViewProj * world;
}
