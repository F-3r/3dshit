#include "3dshit/live_app.hpp"

#include "3dshit/file_watcher.hpp"
#include "3dshit/evaluation_worker.hpp"
#include "3dshit/viewport_camera.hpp"

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <optional>
#include <sstream>
#include <system_error>
#include <string>
#include <utility>
#include <vector>

namespace threedshit {
namespace {

// Keep the forward shader embedded so a PNG capture never depends on a source
// tree, working directory, or external material file. The default raylib
// attribute/uniform names are intentional: DrawMesh supplies the model, normal,
// MVP, diffuse tint, and neutral albedo texture through its normal path.
constexpr char kForwardVertexShader[] = R"GLSL(
#version 330

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragWorldPosition;
out vec3 fragWorldNormal;
out vec2 fragTexCoord;

void main() {
    vec4 worldPosition = matModel * vec4(vertexPosition, 1.0);
    fragWorldPosition = worldPosition.xyz;
    fragWorldNormal = normalize(mat3(matNormal) * vertexNormal);
    fragTexCoord = vertexTexCoord;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

constexpr char kForwardFragmentShader[] = R"GLSL(
#version 330

in vec3 fragWorldPosition;
in vec3 fragWorldNormal;
in vec2 fragTexCoord;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 lightDirection;
uniform float lightIntensity;
uniform vec3 skyColor;
uniform vec3 groundColor;
uniform float fillIntensity;
uniform vec3 rimColor;
uniform float rimIntensity;
uniform float rimPower;
uniform vec3 viewPosition;
uniform float materialMetallic;
uniform float materialRoughness;
uniform float materialSpecular;
uniform float flatColorEnabled;
uniform float emission;
uniform int pointCount;
uniform vec4 pointPositionRange[8];
uniform vec4 pointColorIntensity[8];
uniform int renderPass;
uniform sampler2D shadowMap;
uniform mat4 lightVP;
uniform float castShadow;
uniform float shadowSpan;

uniform sampler2D cameraDepth;
uniform mat4 cameraVP;
uniform mat4 inverseVP;
uniform float occlusion;
uniform float bevelFacet;

float unpackDepth(vec3 d) {
    return dot(d, vec3(1.0, 1.0/255.0, 1.0/65025.0));
}

// Integrate nearby visible surfaces above the receiving tangent plane.
// A fixed spiral keeps the result stable between frames and captures.
float ambientVisibility(vec3 normal) {
    if (occlusion <= 0.0) return 1.0;
    vec4 clip = cameraVP * vec4(fragWorldPosition, 1.0);
    vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
    vec2 size = vec2(textureSize(cameraDepth, 0));
    // Rotate the kernel on a fixed four-pixel lattice to break up bands.
    float angle = mod(dot(mod(floor(gl_FragCoord.xy), 4.0), vec2(5.0, 3.0)), 7.0);
    vec2 direction = vec2(cos(angle), sin(angle));
    float sum = 0.0;
    float radius = 0.04 * size.y;
    for (int i = 0; i < 48; i++) {
        float t = (float(i) + 0.5) / 48.0;
        direction = mat2(-0.73737, 0.67549, -0.67549, -0.73737) * direction;
        vec2 q = (floor(uv * size + direction * (1.0 + radius * t*t)) + 0.5) / size;
        if (any(lessThan(q, vec2(0))) || any(greaterThan(q, vec2(1)))) continue;
        float z = unpackDepth(texture(cameraDepth, q).rgb);
        if (z >= 1.0) continue;
        vec4 other = inverseVP * vec4(vec3(q, z) * 2.0 - 1.0, 1.0);
        vec3 delta = other.xyz / other.w - fragWorldPosition;
        float distance = max(length(delta), 0.00001);
        float cosAngle = max(0.0, dot(normal, delta) / distance - 0.055);
        sum += cosAngle * (1.0 - smoothstep(0.025, 0.10, distance / clip.w *
                      length(vec3(cameraVP[0].y, cameraVP[1].y, cameraVP[2].y)) * 0.5));
    }
    return exp(-occlusion * sum * 0.102);
}

float visibility(vec3 normal, vec3 light) {
    if (castShadow <= 0.0) return 1.0;
    float slope = 1.0 - max(dot(normal, light), 0.0);
    float texel = 1.0 / float(textureSize(shadowMap, 0).x);
    vec3 offset = (normal * (1.4 + 2.4 * slope) + light * 0.45) * shadowSpan * texel;
    vec3 p = (lightVP * vec4(fragWorldPosition + offset, 1.0)).xyz * 0.5 + 0.5;
    if (any(lessThan(p, vec3(0))) || any(greaterThan(p, vec3(1)))) return 1.0;
    float blocked = 0.0;
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            vec3 packedDepth = texture(shadowMap, p.xy + vec2(x,y) * texel).rgb;
            float depth = unpackDepth(packedDepth);
            blocked += step(depth, p.z);
        }
    }
    return 1.0 - castShadow * blocked / 25.0;
}


out vec4 finalColor;

vec3 srgbToLinear(vec3 encoded) {
    bvec3 cutoff = lessThanEqual(encoded, vec3(0.04045));
    vec3 low = encoded / 12.92;
    vec3 high = pow((encoded + 0.055) / 1.055, vec3(2.4));
    return mix(high, low, cutoff);
}

vec3 linearToSrgb(vec3 linearColor) {
    vec3 bounded = max(linearColor, vec3(0.0));
    bvec3 cutoff = lessThanEqual(bounded, vec3(0.0031308));
    vec3 low = bounded * 12.92;
    vec3 high = 1.055 * pow(bounded, vec3(1.0 / 2.4)) - 0.055;
    return mix(high, low, cutoff);
}

void main() {
    vec4 encodedAlbedo = texture(texture0, fragTexCoord) * colDiffuse;
    if (renderPass == 1) {
        // Store window depth in RGB8 without requiring a depth sampler.
        vec3 d = fract(gl_FragCoord.z * vec3(1.0, 255.0, 65025.0));
        finalColor = vec4(d - vec3(d.yz, 0.0) / 255.0, 1.0);
        return;
    }
    if (renderPass == 2) {
        finalColor = vec4(emission * encodedAlbedo.rgb, 1.0);
        return;
    }
    if (flatColorEnabled > 0.5) {
        finalColor = encodedAlbedo;
        return;
    }
    vec3 albedo = srgbToLinear(encodedAlbedo.rgb);
    vec3 normal = normalize(fragWorldNormal);
    vec3 geometric = normalize(cross(dFdx(fragWorldPosition), dFdy(fragWorldPosition)));
    normal = normalize(mix(normal, geometric, bevelFacet));
    vec3 light = normalize(lightDirection);
    vec3 view = normalize(viewPosition - fragWorldPosition);
    vec3 halfVector = normalize(light + view);
    // Preserve a gradual lit-side ramp while allowing a small amount of light
    // to wrap past the geometric terminator. This avoids an artificial hard
    // band on smoothly-normaled primitives; flat faces stay crisp because
    // their normals remain constant across each face.
    float diffuse = smoothstep(-0.15, 1.0, dot(normal, light));
    float skyAmount = normal.y * 0.5 + 0.5;
    vec3 fillColor = mix(srgbToLinear(groundColor), srgbToLinear(skyColor), skyAmount);
    float roughness = clamp(materialRoughness, 0.0, 1.0);
    float shininess = mix(96.0, 4.0, roughness);
    float specular = pow(max(dot(normal, halfVector), 0.0), shininess) *
                     materialSpecular * (1.0 - clamp(materialMetallic, 0.0, 1.0));
    vec3 specularColor = mix(vec3(1.0), albedo, clamp(materialMetallic, 0.0, 1.0));
    float rim = pow(1.0 - max(dot(normal, view), 0.0), clamp(rimPower, 1.0, 16.0)) *
                clamp(rimIntensity, 0.0, 1.0);
    vec3 lit = albedo * (fillColor * clamp(fillIntensity, 0.0, 1.0) +
                         diffuse * clamp(lightIntensity, 0.0, 1.0) * 0.82) +
               specularColor * specular * clamp(lightIntensity, 0.0, 1.0) +
               albedo * srgbToLinear(rimColor) * rim;
    // Carry a narrow highlight across the crest of faceted bevels.
    // The smooth normal changes along the arc, the face normal stays fixed.
    float crest = smoothstep(0.984, 0.999, dot(geometric, normalize(fragWorldNormal)));
    float curved = smoothstep(0.0001, 0.002, length(fwidth(fragWorldNormal)));
    lit += bevelFacet * curved * crest * diffuse * specularColor *
           materialSpecular * lightIntensity * (1.0 - roughness);
    float sun = visibility(geometric, light);
    lit *= ambientVisibility(geometric);
    lit *= mix(vec3(0.28, 0.30, 0.36), vec3(1.0), sun);
    // Local illumination is independent of the directional shadow map.
    // A finite core prevents hot pixels near a source, and the squared
    // cutoff brings both intensity and slope to zero at the range limit.
    for (int i = 0; i < pointCount; ++i) {
        vec3 delta = pointPositionRange[i].xyz - fragWorldPosition;
        float range = pointPositionRange[i].w;
        float d2 = dot(delta, delta);
        if (d2 >= range * range || d2 < 1e-12) continue;
        vec3 incoming = delta * inversesqrt(d2);
        float facing = max(dot(normal, incoming), 0.0);
        if (facing <= 0.0) continue;
        float ratio = d2 / (range * range);
        float attenuation = (1.0 - ratio) * (1.0 - ratio) / (1.0 + 8.0 * ratio);
        vec4 source = pointColorIntensity[i];
        vec3 radiance = srgbToLinear(source.rgb) * source.a * attenuation;
        vec3 halfway = normalize(incoming + view);
        float highlight = pow(max(dot(normal, halfway), 0.0), shininess);
        lit += radiance * facing * (albedo + specularColor * materialSpecular * highlight);
    }
    lit = mix(lit, albedo * 1.55, emission);
    finalColor = vec4(linearToSrgb(lit), encodedAlbedo.a);
}
)GLSL";

::Color ray_color(const Color& color) {
    auto channel = [](float value) {
        return static_cast<unsigned char>(std::clamp(value, 0.0F, 1.0F) * 255.0F + 0.5F);
    };
    return {channel(color.r), channel(color.g), channel(color.b), channel(color.a)};
}

// Separable Gaussian on a reduced-resolution, depth-tested emission mask.
constexpr char kBloomShader[] = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 strideUV;
out vec4 finalColor;
void main() {
    vec3 sum = vec3(0);
    float total = 0;
    for (int i = -16; i <= 16; ++i) {
        float w = exp(-float(i*i)/72.0);
        sum += w * texture(texture0, fragTexCoord + float(i) * strideUV).rgb;
        total += w;
    }
    vec3 glow = sum / total;
    if (strideUV.y > 0.0) glow = min(glow * 1.4, vec3(1.0));
    finalColor = vec4(glow, max(glow.r, max(glow.g, glow.b)));
}
)GLSL";

// Sweep a sphere over an inset box. Radius is a fraction of the shortest
// side, so long, thin parts retain circular fillets after model scaling.
Vec3 bevel_radii(Vec3 scale, float fraction) {
    const float x = std::abs(scale.x), y = std::abs(scale.y), z = std::abs(scale.z);
    const float radius = std::min({x, y, z}) * fraction;
    if (radius <= 0) return {};
    return {radius / x, radius / y, radius / z};
}

Mesh make_rounded_box(Vec3 radius, int steps) {
    Mesh mesh{};
    const int cells = 2 * steps + 1;
    mesh.triangleCount = 12 * cells * cells;
    mesh.vertexCount = 3 * mesh.triangleCount;
    mesh.vertices = static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(mesh.vertexCount * 2 * sizeof(float)));
    if (!mesh.vertices || !mesh.normals || !mesh.texcoords) {
        UnloadMesh(mesh);
        return {};
    }
    const float r[] = {radius.x, radius.y, radius.z};
    int index = 0;
    for (int axis = 0; axis < 3; ++axis) {
        for (int sign : {-1, 1}) {
            const int u = (axis + (sign > 0 ? 1 : 2)) % 3;
            const int v = (axis + (sign > 0 ? 2 : 1)) % 3;
            auto vertex = [&](int i, int j) {
                // The middle cell spans the flat face. Adjacent patches
                // have identical boundary normals, even at the corners.
                int grid[3]{};
                grid[axis] = sign < 0 ? 0 : cells;
                grid[u] = i;
                grid[v] = j;
                float n[3]{};
                float length2 = 0;
                for (int k = 0; k < 3; ++k) {
                    n[k] = static_cast<float>(grid[k] - steps - (grid[k] > steps));
                    length2 += n[k] * n[k];
                }
                const float length = std::sqrt(length2);
                for (int k = 0; k < 3; ++k) {
                    const float inset = (grid[k] > steps ? 1 : -1) * (0.5F - r[k]);
                    mesh.vertices[3 * index + k] = inset + r[k] * n[k] / length;
                    // Inverse transpose in the vertex shader cancels this scale.
                    mesh.normals[3 * index + k] = n[k] / std::max(r[k], 1e-12F);
                }
                mesh.texcoords[index * 2] = static_cast<float>(i) / cells;
                mesh.texcoords[index * 2 + 1] = static_cast<float>(j) / cells;
                ++index;
            };
            for (int i = 0; i < cells; ++i) {
                for (int j = 0; j < cells; ++j) {
                    vertex(i, j); vertex(i + 1, j); vertex(i + 1, j + 1);
                    vertex(i, j); vertex(i + 1, j + 1); vertex(i, j + 1);
                }
            }
        }
    }
    UploadMesh(&mesh, false);
    return mesh;
}

// Revolve the two quarter-circle shoulders and the straight barrel about Y.
// The same mesh is used for picking, the depth passes and surface shading.
Mesh make_beveled_cylinder(Vec3 r, int steps, int sides) {
    Mesh mesh{};
    mesh.triangleCount = sides * (4 * steps + 4);
    mesh.vertexCount = mesh.triangleCount * 3;
    mesh.vertices = static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(mesh.vertexCount * 2 * sizeof(float)));
    if (!mesh.vertices || !mesh.normals || !mesh.texcoords) {
        UnloadMesh(mesh);
        return {};
    }
    struct Sample { ::Vector3 p, n; };
    int index = 0;
    auto emit = [&](Sample vertex) {
        const auto [x, y, z] = vertex.p;
        const auto [nx, ny, nz] = vertex.n;
        mesh.vertices[3 * index] = x;
        mesh.vertices[3 * index + 1] = y;
        mesh.vertices[3 * index + 2] = z;
        mesh.normals[3 * index] = nx;
        mesh.normals[3 * index + 1] = ny;
        mesh.normals[3 * index + 2] = nz;
        mesh.texcoords[2 * index] = x + 0.5F;
        mesh.texcoords[2 * index + 1] = y + 0.5F;
        ++index;
    };
    const auto sample = [&](int side, int row) -> Sample {
        const float angle = 2.0F * PI * (side % sides) / sides;
        const float x = std::cos(angle), z = std::sin(angle);
        const bool top = row > steps;
        const int arc = top ? row - steps - 1 : steps - row;
        const float t = 0.5F * PI * arc / steps;
        const float radial = arc == steps ? 0.0F : std::cos(t);
        const float vertical = std::sin(t);
        const float sign = top ? 1.0F : -1.0F;
        return {{x * (0.5F - r.x * (1 - radial)),
                 sign * (0.5F - r.y * (1 - vertical)),
                 z * (0.5F - r.z * (1 - radial))},
                {x * radial / std::max(r.x, 1e-12F),
                 sign * vertical / std::max(r.y, 1e-12F),
                 z * radial / std::max(r.z, 1e-12F)}};
    };
    for (int i = 0; i < sides; ++i) {
        Sample a = sample(i, 0), b = sample(i + 1, 0);
        emit({{0, -0.5F, 0}, {0, -1, 0}}); emit(a); emit(b);
        for (int row = 1; row <= 2 * steps + 1; ++row) {
            const auto c = sample(i, row), d = sample(i + 1, row);
            emit(a); emit(c); emit(b);
            emit(b); emit(c); emit(d);
            a = c;
            b = d;
        }
        emit({{0, 0.5F, 0}, {0, 1, 0}}); emit(b); emit(a);
    }
    UploadMesh(&mesh, false);
    return mesh;
}

Mesh make_wedge_mesh() {
    // Unit triangular prism matching the old immediate-mode wedge, but with
    // explicit per-face normals so it can use the same shader as every other
    // primitive. Non-indexed triangles keep the face normals intentionally flat.
    const ::Vector3 a{-0.5F, -0.5F, -0.5F};
    const ::Vector3 b{0.5F, -0.5F, -0.5F};
    const ::Vector3 c{-0.5F, 0.5F, -0.5F};
    const ::Vector3 d{-0.5F, -0.5F, 0.5F};
    const ::Vector3 e{0.5F, -0.5F, 0.5F};
    const ::Vector3 f{-0.5F, 0.5F, 0.5F};
    const ::Vector3 slope{0.707106769F, 0.707106769F, 0.0F};
    struct Triangle {
        ::Vector3 a;
        ::Vector3 b;
        ::Vector3 c;
        ::Vector3 normal;
    };
    const std::array<Triangle, 8> triangles{{
        {a, c, b, {0.0F, 0.0F, -1.0F}},
        {d, e, f, {0.0F, 0.0F, 1.0F}},
        {a, b, e, {0.0F, -1.0F, 0.0F}},
        {a, e, d, {0.0F, -1.0F, 0.0F}},
        {a, d, f, {-1.0F, 0.0F, 0.0F}},
        {a, f, c, {-1.0F, 0.0F, 0.0F}},
        {c, f, e, slope},
        {c, e, b, slope},
    }};

    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(triangles.size() * 3U);
    mesh.triangleCount = static_cast<int>(triangles.size());
    mesh.vertices = static_cast<float*>(MemAlloc(
        static_cast<unsigned int>(mesh.vertexCount * 3 * sizeof(float))));
    mesh.texcoords = static_cast<float*>(MemAlloc(
        static_cast<unsigned int>(mesh.vertexCount * 2 * sizeof(float))));
    mesh.normals = static_cast<float*>(MemAlloc(
        static_cast<unsigned int>(mesh.vertexCount * 3 * sizeof(float))));
    if (mesh.vertices == nullptr || mesh.texcoords == nullptr || mesh.normals == nullptr) {
        UnloadMesh(mesh);
        return {};
    }

    int vertex = 0;
    for (const Triangle& triangle : triangles) {
        for (const ::Vector3 point : {triangle.a, triangle.b, triangle.c}) {
            mesh.vertices[vertex * 3] = point.x;
            mesh.vertices[vertex * 3 + 1] = point.y;
            mesh.vertices[vertex * 3 + 2] = point.z;
            mesh.normals[vertex * 3] = triangle.normal.x;
            mesh.normals[vertex * 3 + 1] = triangle.normal.y;
            mesh.normals[vertex * 3 + 2] = triangle.normal.z;
            mesh.texcoords[vertex * 2] = 0.0F;
            mesh.texcoords[vertex * 2 + 1] = 0.0F;
            ++vertex;
        }
    }
    UploadMesh(&mesh, false);
    return mesh;
}

Mesh make_frustum_mesh(float top_radius, int sides) {
    // Unit cone base radius is 0.5. top_radius is measured in the same space.
    Mesh mesh{};
    mesh.triangleCount = sides * 4;
    mesh.vertexCount = mesh.triangleCount * 3;
    mesh.vertices = static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(mesh.vertexCount * 2 * sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(mesh.vertexCount * 3 * sizeof(float)));
    if (!mesh.vertices || !mesh.texcoords || !mesh.normals) {
        UnloadMesh(mesh);
        return {};
    }
    int vertex = 0;
    auto triangle = [&](::Vector3 a, ::Vector3 b, ::Vector3 c, ::Vector3 normal) {
        for (const ::Vector3 point : {a, b, c}) {
            mesh.vertices[vertex * 3] = point.x;
            mesh.vertices[vertex * 3 + 1] = point.y;
            mesh.vertices[vertex * 3 + 2] = point.z;
            mesh.normals[vertex * 3] = normal.x;
            mesh.normals[vertex * 3 + 1] = normal.y;
            mesh.normals[vertex * 3 + 2] = normal.z;
            mesh.texcoords[vertex * 2] = 0.0F;
            mesh.texcoords[vertex * 2 + 1] = 0.0F;
            ++vertex;
        }
    };
    constexpr float tau = 6.2831853071795864769F;
    for (int side = 0; side < sides; ++side) {
        const float a = tau * static_cast<float>(side) / static_cast<float>(sides);
        const float b = tau * static_cast<float>(side + 1) / static_cast<float>(sides);
        const ::Vector3 low_a{0.5F * std::cos(a), -0.5F, 0.5F * std::sin(a)};
        const ::Vector3 low_b{0.5F * std::cos(b), -0.5F, 0.5F * std::sin(b)};
        const ::Vector3 high_a{top_radius * std::cos(a), 0.5F, top_radius * std::sin(a)};
        const ::Vector3 high_b{top_radius * std::cos(b), 0.5F, top_radius * std::sin(b)};
        const ::Vector3 edge{low_b.x - low_a.x, 0.0F, low_b.z - low_a.z};
        const ::Vector3 rise{high_a.x - low_a.x, 1.0F, high_a.z - low_a.z};
        const ::Vector3 normal = Vector3Normalize(Vector3CrossProduct(rise, edge));
        triangle(low_a, high_a, high_b, normal);
        triangle(low_a, high_b, low_b, normal);
        triangle({0.0F, -0.5F, 0.0F}, low_a, low_b, {0.0F, -1.0F, 0.0F});
        triangle({0.0F, 0.5F, 0.0F}, high_b, high_a, {0.0F, 1.0F, 0.0F});
    }
    UploadMesh(&mesh, false);
    return mesh;
}

// Keep one uploaded, normal-bearing mesh for every primitive and one shared
// forward material for the session. Live preview and PNG capture both call the
// same draw_viewport_contents -> draw_part path below. This cache owns only
// renderer resources; ModelDocument remains raylib-independent.
class PrimitiveMeshCache {
public:
    PrimitiveMeshCache() = default;
    PrimitiveMeshCache(const PrimitiveMeshCache&) = delete;
    PrimitiveMeshCache& operator=(const PrimitiveMeshCache&) = delete;

    ~PrimitiveMeshCache() { unload(); }

    bool initialize() {
        if (initialized_) return true;

        const auto store = [this](Primitive primitive, Mesh mesh) {
            const std::size_t index = primitive_index(primitive);
            meshes_[index] = mesh;
            bounds_[index] = GetMeshBoundingBox(mesh);
            // GenMesh* transfers a result to this cache even when GPU upload
            // is incomplete. Keep ownership independent from usability so a
            // partial initialization can release every returned mesh.
            owned_[index] = true;
            usable_[index] = mesh_is_usable(mesh);
            TraceLog(LOG_INFO, "RENDER: primitive mesh upload (%s)",
                     primitive_label(primitive));
        };

        store(Primitive::Cube, GenMeshCube(1.0F, 1.0F, 1.0F));
        store(Primitive::Cylinder, GenMeshCylinder(0.5F, 1.0F, 20));
        store(Primitive::Cone, GenMeshCone(0.5F, 1.0F, 20));
        store(Primitive::Sphere, GenMeshSphere(0.5F, 16, 16));
        store(Primitive::Plane, GenMeshCube(1.0F, 0.02F, 1.0F));
        store(Primitive::Wedge, make_wedge_mesh());
        store(Primitive::Torus, GenMeshTorus(0.65F, 0.22F, 24, 12));
        store(Primitive::Capsule, GenMeshCylinder(0.28F, 1.45F, 16));
        store(Primitive::Pipe, GenMeshTorus(0.55F, 0.18F, 20, 12));
        const auto box = primitive_default_parameters(Primitive::RoundedBox);
        store(Primitive::RoundedBox, make_rounded_box(
            bevel_radii({1, 1, 1}, box.corner_radius), box.bevel_segments));

        const auto cylinder = primitive_default_parameters(Primitive::BeveledCylinder);
        store(Primitive::BeveledCylinder, make_beveled_cylinder(
            bevel_radii({1, 1, 1}, cylinder.corner_radius), cylinder.bevel_segments, cylinder.sides));

        for (const Primitive primitive : {Primitive::Cube, Primitive::Cylinder,
                                          Primitive::Cone, Primitive::Sphere,
                                          Primitive::Plane, Primitive::Wedge,
                                          Primitive::Torus, Primitive::Capsule,
                                          Primitive::Pipe, Primitive::RoundedBox,
                                          Primitive::BeveledCylinder}) {
            const std::size_t index = primitive_index(primitive);
            if (usable_[index]) continue;
            TraceLog(LOG_WARNING, "RENDER: primitive mesh unavailable (%s)",
                     primitive_label(primitive));
        }

        material_ = LoadMaterialDefault();
        const Shader forward_shader = LoadShaderFromMemory(kForwardVertexShader,
                                                            kForwardFragmentShader);
        if (IsShaderValid(forward_shader)) material_.shader = forward_shader;
        else if (forward_shader.locs != nullptr) UnloadShader(forward_shader);
        if (material_.maps != nullptr && material_.shader.id != rlGetShaderIdDefault()) {
            const Image albedo_image = GenImageColor(1, 1, ::Color{255, 255, 255, 255});
            const Texture2D albedo = LoadTextureFromImage(albedo_image);
            UnloadImage(albedo_image);
            if (albedo.id != 0) SetMaterialTexture(&material_, MATERIAL_MAP_DIFFUSE, albedo);
        }
        material_loaded_ = material_.maps != nullptr && IsShaderValid(material_.shader);
        if (material_loaded_) {
            light_direction_location_ = GetShaderLocation(material_.shader, "lightDirection");
            light_intensity_location_ = GetShaderLocation(material_.shader, "lightIntensity");
            sky_color_location_ = GetShaderLocation(material_.shader, "skyColor");
            ground_color_location_ = GetShaderLocation(material_.shader, "groundColor");
            fill_intensity_location_ = GetShaderLocation(material_.shader, "fillIntensity");
            rim_color_location_ = GetShaderLocation(material_.shader, "rimColor");
            rim_intensity_location_ = GetShaderLocation(material_.shader, "rimIntensity");
            rim_power_location_ = GetShaderLocation(material_.shader, "rimPower");
            view_position_location_ = GetShaderLocation(material_.shader, "viewPosition");
            metallic_location_ = GetShaderLocation(material_.shader, "materialMetallic");
            roughness_location_ = GetShaderLocation(material_.shader, "materialRoughness");
            material_.shader.locs[SHADER_LOC_MAP_SPECULAR] =
                GetShaderLocation(material_.shader, "cameraDepth");
            facet_location_ = GetShaderLocation(material_.shader, "bevelFacet");
            point_count_location_ = GetShaderLocation(material_.shader, "pointCount");
            point_position_location_ = GetShaderLocation(material_.shader, "pointPositionRange[0]");
            point_color_location_ = GetShaderLocation(material_.shader, "pointColorIntensity[0]");
            emission_location_ = GetShaderLocation(material_.shader, "emission");
            material_.shader.locs[SHADER_LOC_MAP_NORMAL] =
                GetShaderLocation(material_.shader, "shadowMap");
            specular_location_ = GetShaderLocation(material_.shader, "materialSpecular");
            flat_color_location_ = GetShaderLocation(material_.shader, "flatColorEnabled");
            material_loaded_ = light_direction_location_ >= 0 &&
                               light_intensity_location_ >= 0 &&
                               sky_color_location_ >= 0 && ground_color_location_ >= 0 &&
                               fill_intensity_location_ >= 0 &&
                               rim_color_location_ >= 0 && rim_intensity_location_ >= 0 &&
                               rim_power_location_ >= 0 &&
                               view_position_location_ >= 0 && metallic_location_ >= 0 &&
                               roughness_location_ >= 0 && specular_location_ >= 0;
            material_loaded_ = material_loaded_ && flat_color_location_ >= 0;
        }
        material_owned_ = true;
        initialized_ = true;
        std::size_t loaded_count = 0;
        for (const bool usable : usable_) loaded_count += usable ? 1U : 0U;
        TraceLog(loaded_count == primitive_count && material_loaded_ ? LOG_INFO : LOG_WARNING,
                 "RENDER: primitive mesh cache ready (%zu reusable meshes, shared forward shader %s)",
                 loaded_count, material_loaded_ ? "ready" : "unavailable");
        if (loaded_count != primitive_count || !material_loaded_) {
            unload();
            return false;
        }
        TraceLog(LOG_INFO, "RENDER: built-in albedo 1x1, material soft-plastic defaults");
        return true;
    }

    void unload() {
        for (std::size_t index = 0; index < meshes_.size(); ++index) {
            if (owned_[index]) {
                TraceLog(LOG_INFO, "RENDER: primitive mesh unload (%zu)", index);
                UnloadMesh(meshes_[index]);
            }
            owned_[index] = false;
            usable_[index] = false;
            bounds_[index] = {};
        }
        for (auto& entry : bevels_) {
            if (entry.steps) UnloadMesh(entry.mesh);
            entry = {};
        }
        // The material borrows both render textures during forward draws.
        if (material_.maps) material_.maps[MATERIAL_MAP_NORMAL].texture = {};
        if (material_.maps) material_.maps[MATERIAL_MAP_SPECULAR].texture = {};
        if (depth_.id) UnloadRenderTexture(depth_);
        depth_ = {};
        if (shadow_.id) UnloadRenderTexture(shadow_);
        shadow_ = {};
        for (auto& target : bloom_) {
            if (target.id) UnloadRenderTexture(target);
            target = {};
        }
        if (blur_.id && blur_.id != rlGetShaderIdDefault()) UnloadShader(blur_);
        blur_ = {};
        if (material_owned_) UnloadMaterial(material_);
        material_ = {};
        material_owned_ = false;
        material_loaded_ = false;
        initialized_ = false;
        light_direction_location_ = -1;
        light_intensity_location_ = -1;
        sky_color_location_ = -1;
        ground_color_location_ = -1;
        fill_intensity_location_ = -1;
        rim_color_location_ = -1;
        rim_intensity_location_ = -1;
        rim_power_location_ = -1;
        view_position_location_ = -1;
        metallic_location_ = -1;
        roughness_location_ = -1;
        specular_location_ = -1;
        flat_color_location_ = -1;
    }

    [[nodiscard]] const Mesh* mesh_for(Primitive primitive) const noexcept {
        if (!material_loaded_ || !is_valid_primitive(primitive)) return nullptr;
        const std::size_t index = primitive_index(primitive);
        return usable_[index] ? &meshes_[index] : nullptr;
    }

    [[nodiscard]] const BoundingBox* bounds_for(Primitive primitive) const noexcept {
        if (!is_valid_primitive(primitive)) return nullptr;
        const std::size_t index = primitive_index(primitive);
        return usable_[index] ? &bounds_[index] : nullptr;
    }

    const Mesh* part_mesh(const Part& part) const {
        const bool cylinder = part.primitive == Primitive::BeveledCylinder;
        if (!cylinder && part.primitive != Primitive::RoundedBox) return mesh_for(part.primitive);
        const auto defaults = primitive_default_parameters(part.primitive);
        const auto& p = part.parameters;
        const auto steps = p.bevel_segments ? p.bevel_segments : defaults.bevel_segments;
        const auto sides = cylinder && p.sides ? p.sides : defaults.sides;
        const Vec3 radii = bevel_radii(part.transform.scale,
            p.corner_radius > 0 ? p.corner_radius : defaults.corner_radius);
        if (steps == defaults.bevel_segments && sides == defaults.sides &&
            radii == bevel_radii({1, 1, 1}, defaults.corner_radius)) return mesh_for(part.primitive);
        for (const auto& entry : bevels_) {
            if (entry.steps == steps && entry.sides == sides && entry.radii == radii)
                return &entry.mesh;
        }
        auto& entry = bevels_[next_bevel_++ % bevels_.size()];
        if (entry.steps) UnloadMesh(entry.mesh);
        entry = {steps, sides, radii, cylinder ? make_beveled_cylinder(radii, steps, sides)
                                               : make_rounded_box(radii, steps)};
        if (!mesh_is_usable(entry.mesh)) {
            UnloadMesh(entry.mesh);
            entry = {};
            return mesh_for(part.primitive);
        }
        return &entry.mesh;
    }

    void set_frame(const ViewportLighting& lighting, const ::Vector3& view_position) const {
        static_assert(max_point_lights == 8, "Keep GLSL point arrays in sync");
        const int count = static_cast<int>(std::min(max_point_lights, lighting.point_lights.size()));
        SetShaderValue(material_.shader, point_count_location_, &count, SHADER_UNIFORM_INT);
        if (count > 0) {
            std::array<::Vector4, max_point_lights> positions{}, colors{};
            for (int i = 0; i < count; ++i) {
                const auto& light = lighting.point_lights[i];
                positions[i] = {light.position.x, light.position.y, light.position.z, light.range};
                colors[i] = {light.color.r, light.color.g, light.color.b, light.intensity * light.color.a};
            }
            SetShaderValueV(material_.shader, point_position_location_, positions.data(),
                            SHADER_UNIFORM_VEC4, count);
            SetShaderValueV(material_.shader, point_color_location_, colors.data(),
                            SHADER_UNIFORM_VEC4, count);
        }
        const float direction[3] = {lighting.direction.x, lighting.direction.y,
                                    lighting.direction.z};
        const float intensity = lighting.intensity;
        const float sky_color[3] = {lighting.sky_color.r, lighting.sky_color.g,
                                    lighting.sky_color.b};
        const float ground_color[3] = {lighting.ground_color.r,
                                       lighting.ground_color.g,
                                       lighting.ground_color.b};
        const float fill_intensity = lighting.fill_intensity;
        const float rim_color[3] = {lighting.rim_color.r, lighting.rim_color.g,
                                    lighting.rim_color.b};
        const float rim_intensity = lighting.rim_intensity;
        const float rim_power = lighting.rim_power;
        const float position[3] = {view_position.x, view_position.y, view_position.z};
        SetShaderValue(material_.shader, light_direction_location_, direction,
                       SHADER_UNIFORM_VEC3);
        SetShaderValue(material_.shader, light_intensity_location_, &intensity,
                       SHADER_UNIFORM_FLOAT);
        SetShaderValue(material_.shader, sky_color_location_, sky_color,
                       SHADER_UNIFORM_VEC3);
        SetShaderValue(material_.shader, ground_color_location_, ground_color,
                       SHADER_UNIFORM_VEC3);
        SetShaderValue(material_.shader, fill_intensity_location_, &fill_intensity,
                       SHADER_UNIFORM_FLOAT);
        SetShaderValue(material_.shader, rim_color_location_, rim_color,
                       SHADER_UNIFORM_VEC3);
        SetShaderValue(material_.shader, rim_intensity_location_, &rim_intensity,
                       SHADER_UNIFORM_FLOAT);
        SetShaderValue(material_.shader, rim_power_location_, &rim_power,
                       SHADER_UNIFORM_FLOAT);
        SetShaderValue(material_.shader, view_position_location_, position,
                       SHADER_UNIFORM_VEC3);
    }

    void set_part_material(const MaterialStyle& style, bool faceted) const {
        const float facet = faceted ? 0.78F : 0.0F;
        SetShaderValue(material_.shader, facet_location_, &facet, SHADER_UNIFORM_FLOAT);
        const float metallic = std::clamp(style.metallic, 0.0F, 1.0F);
        const float roughness = std::clamp(style.roughness, 0.0F, 1.0F);
        const float specular = std::clamp(style.specular, 0.0F, 1.0F);
        SetShaderValue(material_.shader, metallic_location_, &metallic,
                       SHADER_UNIFORM_FLOAT);
        SetShaderValue(material_.shader, roughness_location_, &roughness,
                       SHADER_UNIFORM_FLOAT);
        SetShaderValue(material_.shader, emission_location_, &style.emission,
                       SHADER_UNIFORM_FLOAT);
        SetShaderValue(material_.shader, specular_location_, &specular,
                       SHADER_UNIFORM_FLOAT);
    }

    void prepare(const ModelDocument&, const Camera3D&, const ViewportLighting&,
                 const ViewportEffects&, int width, int height);
    void draw_bloom(int pass, int width, int height) const;

    void set_pass(int pass, float strength = 0, Texture2D shadow = {},
                  Matrix light_vp = {}, float span = 0) const {
        const auto shader = material_.shader;
        material_.maps[MATERIAL_MAP_NORMAL].texture = shadow;
        SetShaderValue(shader, GetShaderLocation(shader, "renderPass"), &pass, SHADER_UNIFORM_INT);
        SetShaderValue(shader, GetShaderLocation(shader, "castShadow"), &strength, SHADER_UNIFORM_FLOAT);
        if (strength > 0) {
            SetShaderValueMatrix(shader, GetShaderLocation(shader, "lightVP"), light_vp);
            SetShaderValue(shader, GetShaderLocation(shader, "shadowSpan"), &span, SHADER_UNIFORM_FLOAT);
        }
    }

    void set_flat_color(bool enabled) const {
        const float value = enabled ? 1.0F : 0.0F;
        SetShaderValue(material_.shader, flat_color_location_, &value,
                       SHADER_UNIFORM_FLOAT);
    }

    [[nodiscard]] Material material_for(::Color color) const noexcept {
        Material material = material_;
        if (material.maps != nullptr) material.maps[MATERIAL_MAP_DIFFUSE].color = color;
        return material;
    }

private:

    static constexpr bool is_valid_primitive(Primitive primitive) noexcept {
        return static_cast<std::size_t>(primitive) < primitive_count;
    }

    static constexpr std::size_t primitive_index(Primitive primitive) noexcept {
        return static_cast<std::size_t>(primitive);
    }

    static bool mesh_is_usable(const Mesh& mesh) noexcept {
        // A VAO is optional in raylib. The VBO fallback is usable when the
        // position buffer exists, so do not reject valid vaoId == 0 meshes.
        return mesh.vertexCount > 0 && mesh.normals != nullptr && mesh.vboId != nullptr &&
               mesh.vboId[RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL] > 0 &&
               (mesh.vaoId > 0 || mesh.vboId[RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION] > 0);
    }

    static const char* primitive_label(Primitive primitive) noexcept {
        switch (primitive) {
        case Primitive::Cube: return "cube";
        case Primitive::Cylinder: return "cylinder";
        case Primitive::Cone: return "cone";
        case Primitive::Sphere: return "sphere";
        case Primitive::Plane: return "plane";
        case Primitive::Wedge: return "wedge";
        case Primitive::Torus: return "torus";
        case Primitive::Capsule: return "capsule";
        case Primitive::Pipe: return "pipe";
        case Primitive::RoundedBox: return "rounded-box";
        case Primitive::BeveledCylinder: return "beveled-cylinder";
        }
        return "unknown";
    }

    std::array<Mesh, primitive_count> meshes_{};
    std::array<BoundingBox, primitive_count> bounds_{};
    std::array<bool, primitive_count> owned_{};
    std::array<bool, primitive_count> usable_{};
    struct BevelMesh {
        unsigned steps{};
        unsigned sides{};  // Zero identifies a rounded box.
        Vec3 radii{};
        Mesh mesh{};
    };
    mutable std::array<BevelMesh, 48> bevels_{};
    mutable std::size_t next_bevel_{};
    RenderTexture2D depth_{};
    RenderTexture2D shadow_{};
    std::array<RenderTexture2D, 2> bloom_{};
    Shader blur_{};
    bool bloom_active_{};
    Material material_{};
    int facet_location_{-1};
    int point_count_location_{-1};
    int point_position_location_{-1};
    int point_color_location_{-1};
    int emission_location_{-1};
    int light_direction_location_{-1};
    int light_intensity_location_{-1};
    int sky_color_location_{-1};
    int ground_color_location_{-1};
    int fill_intensity_location_{-1};
    int rim_color_location_{-1};
    int rim_intensity_location_{-1};
    int rim_power_location_{-1};
    int view_position_location_{-1};
    int metallic_location_{-1};
    int roughness_location_{-1};
    int specular_location_{-1};
    int flat_color_location_{-1};
    bool initialized_{false};
    bool material_owned_{false};
    bool material_loaded_{false};
};

Matrix part_transform(const Transform& transform) {
    constexpr float degrees_to_radians = 3.14159265358979323846F / 180.0F;
    Matrix result = MatrixIdentity();
    const auto append = [&result](Matrix next) {
        // rlTranslatef/rlRotatef/rlScalef pre-multiply the current matrix.
        // Preserve that order for DrawMesh, whose transform is supplied as a
        // complete model matrix rather than built on rlgl's matrix stack.
        result = MatrixMultiply(next, result);
    };
    append(MatrixTranslate(transform.position.x, transform.position.y,
                           transform.position.z));
    append(MatrixTranslate(transform.pivot.x, transform.pivot.y, transform.pivot.z));
    append(MatrixRotateZ(transform.rotation.z * degrees_to_radians));
    append(MatrixRotateY(transform.rotation.y * degrees_to_radians));
    append(MatrixRotateX(transform.rotation.x * degrees_to_radians));
    append(MatrixScale(transform.scale.x, transform.scale.y, transform.scale.z));
    append(MatrixTranslate(-transform.pivot.x, -transform.pivot.y, -transform.pivot.z));
    return result;
}

void begin_straight_alpha_composite() {
    // Accumulate premultiplied RGB while preserving Porter-Duff source-over
    // alpha. The transparent PNG export unpremultiplies RGB exactly once.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA,
                              RL_ONE, RL_ONE_MINUS_SRC_ALPHA,
                              RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
}

void draw_part(const Part& part, const MaterialStyle& default_material,
               const PrimitiveMeshCache& mesh_cache, bool outline = false) {
    const Transform& t = part.transform;
    Mesh generated{};
    const Mesh* mesh = mesh_cache.part_mesh(part);
    const PrimitiveParameters defaults = primitive_default_parameters(part.primitive);
    if (part.parameters != defaults && part.parameters != PrimitiveParameters{}) {
        const PrimitiveParameters& parameters = part.parameters;
        switch (part.primitive) {
        case Primitive::Cylinder:
            generated = GenMeshCylinder(0.5F, 1.0F,
                static_cast<int>(parameters.sides == 0 ? 20 : parameters.sides));
            break;
        case Primitive::Cone:
            generated = parameters.top_radius == 0.0F
                ? GenMeshCone(0.5F, 1.0F,
                    static_cast<int>(parameters.sides == 0 ? 20 : parameters.sides))
                : make_frustum_mesh(parameters.top_radius,
                    static_cast<int>(parameters.sides == 0 ? 20 : parameters.sides));
            break;
        case Primitive::Sphere:
            generated = GenMeshSphere(0.5F,
                static_cast<int>(parameters.rings == 0 ? 16 : parameters.rings),
                static_cast<int>(parameters.segments == 0 ? 16 : parameters.segments));
            break;
        case Primitive::Torus:
        case Primitive::Pipe:
            generated = GenMeshTorus(
                parameters.major_radius > 0.0F
                    ? parameters.major_radius
                    : (part.primitive == Primitive::Pipe ? 0.55F : 0.65F),
                parameters.tube_radius > 0.0F
                    ? parameters.tube_radius
                    : (part.primitive == Primitive::Pipe ? 0.18F : 0.22F),
                static_cast<int>(parameters.sides == 0
                    ? (part.primitive == Primitive::Pipe ? 20 : 24)
                    : parameters.sides),
                static_cast<int>(parameters.rings == 0 ? 12 : parameters.rings));
            break;
        case Primitive::Capsule:
            generated = GenMeshCylinder(
                parameters.tube_radius > 0.0F ? parameters.tube_radius : 0.28F,
                1.45F,
                static_cast<int>(parameters.sides == 0 ? 16 : parameters.sides));
            break;
        default:
            break;
        }
        if (generated.vertexCount > 0) {
            mesh = &generated;
        }
    }
    if (mesh == nullptr) return;
    mesh_cache.set_part_material(part.material_override.value_or(default_material),
                                 (part.primitive == Primitive::RoundedBox ||
                                  part.primitive == Primitive::BeveledCylinder) &&
                                 part.parameters.bevel_segments == 1);
    ::Color color = ray_color(part.color);
    color.a = static_cast<unsigned char>(
        static_cast<float>(color.a) * std::clamp(part.opacity, 0.0F, 1.0F) + 0.5F);
    if (part.blend == BlendMode::AlphaBlend || part.blend == BlendMode::Cutout) {
        begin_straight_alpha_composite();
    }
    const bool reflected = t.scale.x * t.scale.y * t.scale.z < 0.0F;
    rlSetCullFace((reflected != outline) ? RL_CULL_FACE_FRONT : RL_CULL_FACE_BACK);
    DrawMesh(*mesh, mesh_cache.material_for(color), part_transform(t));
    rlSetCullFace(RL_CULL_FACE_BACK);
    if (part.blend == BlendMode::AlphaBlend || part.blend == BlendMode::Cutout) {
        EndBlendMode();
    }
    if (generated.vertexCount > 0) UnloadMesh(generated);
}

void draw_contact_shadows(const ModelDocument& model, const ViewportEffects& effects) {
    if (effects.shadow_opacity <= 0.0F) return;
    const float softness = std::clamp(effects.shadow_softness, 0.0F, 1.0F);
    const int layers = softness > 0.0F ? 8 : 1;
    begin_straight_alpha_composite();
    for (const Part& part : model.parts()) {
        if (part.primitive == Primitive::Plane) continue;
        const Transform& transform = part.transform;
        const float radius = std::max(std::fabs(transform.scale.x),
                                      std::fabs(transform.scale.z)) * 0.48F;
        if (radius <= 0.0F) continue;
        const float bottom = transform.position.y - std::fabs(transform.scale.y) * 0.5F;
        const float contact = std::exp(-std::max(bottom, 0.0F) * 0.7F);
        const float total_alpha = std::clamp(
            effects.shadow_opacity * effects.shadow_color.a * contact, 0.0F, 1.0F);
        if (total_alpha <= 0.0F) continue;
        const float layer_alpha = layers == 1
            ? total_alpha
            : 1.0F - std::pow(1.0F - total_alpha, 1.0F / static_cast<float>(layers));
        ::Color color = ray_color(effects.shadow_color);
        color.a = static_cast<unsigned char>(layer_alpha * 255.0F + 0.5F);
        for (int layer = 0; layer < layers; ++layer) {
            const float fraction = layers == 1
                ? 0.0F
                : static_cast<float>(layers - 1 - layer) /
                    static_cast<float>(layers - 1);
            const float layer_radius = radius * (1.0F + softness * 0.65F * fraction);
            const float y = 0.003F + static_cast<float>(layer) * 0.0002F;
            DrawCylinderEx({transform.position.x, y, transform.position.z},
                           {transform.position.x, y + 0.001F, transform.position.z},
                           layer_radius, layer_radius, 48, color);
        }
    }
    EndBlendMode();
}

void draw_silhouette_outlines(const ModelDocument& model,
                              const ViewportEffects& effects,
                              const PrimitiveMeshCache& mesh_cache) {
    if (effects.outline_width <= 0.0F) return;
    mesh_cache.set_flat_color(true);
    rlEnableBackfaceCulling();
    for (const Part& source : model.parts()) {
        Part outline = source;
        const float width = effects.outline_width * 2.0F;
        const auto expand = [width](float scale) {
            return scale < 0.0F ? scale - width : scale + width;
        };
        outline.transform.scale.x = expand(outline.transform.scale.x);
        outline.transform.scale.y = expand(outline.transform.scale.y);
        outline.transform.scale.z = expand(outline.transform.scale.z);
        outline.color = effects.outline_color;
        outline.opacity = 1.0F;
        outline.blend = effects.outline_color.a < 1.0F
            ? BlendMode::AlphaBlend
            : BlendMode::Opaque;
        outline.material_override = MaterialStyle{};
        draw_part(outline, model.material_default(), mesh_cache, true);
    }
    rlSetCullFace(RL_CULL_FACE_BACK);
    mesh_cache.set_flat_color(false);
}

enum class SelectionKind {
    None,
    Part,
    Group,
};

struct SelectionState {
    SelectionKind kind{SelectionKind::None};
    PartId part_id{};
    std::vector<std::string> group_path{};
    RayCollision collision{};

    void clear() {
        kind = SelectionKind::None;
        part_id = 0;
        group_path.clear();
        collision = {};
    }
};

struct PickResult {
    PartId part_id{};
    RayCollision collision{};
};

struct MouseGesture {
    ::Vector2 press_position{};
    bool active{false};
    bool dragged{false};
    bool started_in_viewport{false};
    bool select_group{false};
};

constexpr int kStatusBarHeight = 52;
constexpr int kInspectorWidth = 310;
constexpr float kClickDragThreshold = 5.0F;

bool path_matches(const std::vector<std::string>& path,
                  const std::vector<std::string>& prefix) {
    if (path.size() < prefix.size()) return false;
    for (std::size_t index = 0; index < prefix.size(); ++index) {
        if (path[index] != prefix[index]) return false;
    }
    return true;
}

bool selection_contains(const SelectionState& selection, const Part& part) {
    if (selection.kind == SelectionKind::Part) return selection.part_id == part.id;
    if (selection.kind == SelectionKind::Group) {
        return path_matches(part.group_path, selection.group_path);
    }
    return false;
}

std::string join_group_path(const std::vector<std::string>& path) {
    std::string result;
    for (const std::string& name : path) {
        if (!result.empty()) result += " / ";
        result += name;
    }
    return result;
}

std::string format_vec3(const Vec3& value) {
    std::ostringstream output;
    output << std::fixed << std::setprecision(2)
           << value.x << ", " << value.y << ", " << value.z;
    return output.str();
}

std::string format_float(float value) {
    std::ostringstream output;
    output << std::fixed << std::setprecision(2) << value;
    return output.str();
}

BoundingBox transformed_bounds(const BoundingBox& bounds, const Matrix& transform) {
    const std::array<::Vector3, 8> corners{{
        {bounds.min.x, bounds.min.y, bounds.min.z},
        {bounds.max.x, bounds.min.y, bounds.min.z},
        {bounds.min.x, bounds.max.y, bounds.min.z},
        {bounds.max.x, bounds.max.y, bounds.min.z},
        {bounds.min.x, bounds.min.y, bounds.max.z},
        {bounds.max.x, bounds.min.y, bounds.max.z},
        {bounds.min.x, bounds.max.y, bounds.max.z},
        {bounds.max.x, bounds.max.y, bounds.max.z},
    }};
    BoundingBox result{Vector3Transform(corners.front(), transform),
                       Vector3Transform(corners.front(), transform)};
    for (std::size_t index = 1; index < corners.size(); ++index) {
        const ::Vector3 point = Vector3Transform(corners[index], transform);
        result.min.x = std::min(result.min.x, point.x);
        result.min.y = std::min(result.min.y, point.y);
        result.min.z = std::min(result.min.z, point.z);
        result.max.x = std::max(result.max.x, point.x);
        result.max.y = std::max(result.max.y, point.y);
        result.max.z = std::max(result.max.z, point.z);
    }
    return result;
}

std::optional<PickResult> pick_part(const ModelDocument& model, const Camera3D& camera,
                                    ::Vector2 mouse_position,
                                    const PrimitiveMeshCache& mesh_cache) {
    const Ray ray = GetScreenToWorldRay(mouse_position, camera);
    std::optional<PickResult> closest;
    for (const Part& part : model.parts()) {
        const Mesh* mesh = mesh_cache.part_mesh(part);
        const BoundingBox* local_bounds = mesh_cache.bounds_for(part.primitive);
        if (mesh == nullptr || local_bounds == nullptr) continue;

        const Matrix transform = part_transform(part.transform);
        RayCollision collision{};
        if (mesh->vertices != nullptr) {
            collision = GetRayCollisionMesh(ray, *mesh, transform);
        } else {
            collision = GetRayCollisionBox(ray, transformed_bounds(*local_bounds, transform));
        }
        if (!collision.hit || collision.distance < 0.0F) continue;
        if (!closest || collision.distance < closest->collision.distance) {
            closest = PickResult{part.id, collision};
        }
    }
    return closest;
}

void draw_selection_bounds(const Part& part, const PrimitiveMeshCache& mesh_cache,
                           ::Color color) {
    const BoundingBox* local_bounds = mesh_cache.bounds_for(part.primitive);
    if (local_bounds == nullptr) return;
    DrawBoundingBox(transformed_bounds(*local_bounds, part_transform(part.transform)), color);
}

std::string concise_diagnostic(const EvaluationResult& result) {
    if (result.diagnostics.empty()) return {};
    const Diagnostic& diagnostic = result.diagnostics.front();
    std::string text = std::to_string(diagnostic.line) + ":" +
                       std::to_string(diagnostic.column) + ": " + diagnostic.message;
    if (result.diagnostics.size() > 1) {
        text += " (+" + std::to_string(result.diagnostics.size() - 1) + " more)";
    }
    return text;
}

void update_mouse_gesture(MouseGesture& gesture, bool started_in_viewport) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        gesture.press_position = GetMousePosition();
        gesture.active = true;
        gesture.dragged = false;
        gesture.started_in_viewport = started_in_viewport;
        gesture.select_group = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    }
    if (gesture.active && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        const ::Vector2 delta = GetMousePosition() - gesture.press_position;
        if (std::fabs(delta.x) > kClickDragThreshold ||
            std::fabs(delta.y) > kClickDragThreshold) {
            gesture.dragged = true;
        }
    }
}

void update_orbit(Camera3D& camera, float& yaw, float& pitch, float& distance,
                  MouseGesture& gesture, bool started_in_viewport) {
    update_mouse_gesture(gesture, started_in_viewport);
    if (gesture.started_in_viewport && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        const ::Vector2 delta = GetMouseDelta();
        yaw -= delta.x * 0.006F;
        pitch = std::clamp(pitch - delta.y * 0.006F, -1.45F, 1.45F);
    }
    const float wheel = GetMouseWheelMove();
    if (camera.projection == CAMERA_ORTHOGRAPHIC) {
        camera.fovy = viewport_camera_orthographic_zoom(camera.fovy, wheel);
    } else {
        distance = std::clamp(distance - wheel * std::max(0.5F, distance * 0.1F),
                              1.0F, 250.0F);
    }
    const float horizontal = distance * std::cos(pitch);
    camera.position = {camera.target.x + horizontal * std::sin(yaw),
                       camera.target.y + distance * std::sin(pitch),
                       camera.target.z + horizontal * std::cos(yaw)};
}

void draw_status_bar(const ModelDocument& model, const SelectionState& selection,
                     const std::string& error, bool orbiting) {
    const int top = GetScreenHeight() - kStatusBarHeight;
    DrawRectangle(0, top, GetScreenWidth(), kStatusBarHeight,
                  Fade(::Color{18, 21, 26, 255}, 0.96F));

    std::string selection_text = "No selection";
    if (selection.kind == SelectionKind::Part) {
        const Part* part = model.find(selection.part_id);
        if (part != nullptr) {
            selection_text = "Part #" + std::to_string(part->id);
            if (!part->name.empty()) selection_text += " \"" + part->name + "\"";
            if (!part->group_path.empty()) {
                selection_text += "  group: " + join_group_path(part->group_path);
            }
        }
    } else if (selection.kind == SelectionKind::Group) {
        std::size_t member_count = 0;
        for (const Part& part : model.parts()) {
            if (selection_contains(selection, part)) ++member_count;
        }
        selection_text = "Group: " + join_group_path(selection.group_path) +
                         "  (" + std::to_string(member_count) + " parts)";
    }
    DrawText(selection_text.c_str(), 14, top + 7, 18,
             selection.kind == SelectionKind::None
                 ? ::Color{190, 196, 205, 255}
                 : ::Color{255, 220, 90, 255});

    std::string hint;
    if (!error.empty()) {
        hint = error.size() > 150 ? error.substr(0, 147) + "..." : error;
        DrawText(hint.c_str(), 14, top + 30, 14, ::Color{255, 150, 150, 255});
    } else {
        hint = orbiting ? "click: select  shift-click: group  drag: orbit  wheel: zoom"
                        : "click: select  shift-click: group";
        DrawText(hint.c_str(), 14, top + 30, 14, ::Color{155, 165, 178, 255});
    }
}

void draw_inspector(const ModelDocument& model, const SelectionState& selection) {
    if (selection.kind == SelectionKind::None) return;
    const int x = GetScreenWidth() - kInspectorWidth;
    const int height = GetScreenHeight() - kStatusBarHeight;
    DrawRectangle(x, 0, kInspectorWidth, height, Fade(::Color{16, 19, 24, 255}, 0.94F));
    DrawLine(x, 0, x, height, ::Color{90, 100, 115, 255});
    DrawText("Inspection", x + 16, 16, 22, ::Color{245, 245, 245, 255});

    std::vector<std::string> lines;
    if (selection.kind == SelectionKind::Group) {
        lines.push_back("kind: group");
        lines.push_back("path: " + join_group_path(selection.group_path));
        std::size_t member_count = 0;
        for (const Part& part : model.parts()) {
            if (selection_contains(selection, part)) ++member_count;
        }
        lines.push_back("parts: " + std::to_string(member_count));
    } else if (const Part* part = model.find(selection.part_id)) {
        lines.push_back("kind: part");
        lines.push_back("id: " + std::to_string(part->id));
        lines.push_back("primitive: " + std::string(primitive_name(part->primitive)));
        lines.push_back("name: " + (part->name.empty() ? "<unnamed>" : part->name));
        lines.push_back("group: " +
                        (part->group_path.empty() ? "<none>" : join_group_path(part->group_path)));
        lines.push_back("position: " + format_vec3(part->transform.position));
        lines.push_back("rotation: " + format_vec3(part->transform.rotation));
        lines.push_back("scale: " + format_vec3(part->transform.scale));
        lines.push_back("pivot: " + format_vec3(part->transform.pivot));
        lines.push_back("color: " + format_vec3({part->color.r, part->color.g, part->color.b}));
        lines.push_back("hit distance: " + format_float(selection.collision.distance));
    }
    int y = 56;
    for (const std::string& line : lines) {
        DrawText(line.c_str(), x + 16, y, 16, ::Color{205, 212, 222, 255});
        y += 25;
    }
}

Camera3D fixed_camera(ViewportCameraMode mode, const ViewportCameraState& authored,
                      const AssetFraming& framing, const ModelDocument& model,
                      const PrimitiveMeshCache& mesh_cache) {
    Camera3D camera{};
    camera.target = {authored.target.x, authored.target.y, authored.target.z};
    camera.up = {authored.up.x, authored.up.y, authored.up.z};
    camera.position = {authored.position.x, authored.position.y, authored.position.z};
    camera.fovy = viewport_camera_is_orthographic(mode)
        ? authored.zoom
        : authored.fovy;
    camera.projection = viewport_camera_is_orthographic(mode)
        ? CAMERA_ORTHOGRAPHIC
        : CAMERA_PERSPECTIVE;
    if (framing.fit && !model.empty()) {
        BoundingBox bounds{};
        bool has_bounds = false;
        for (const Part& part : model.parts()) {
            const BoundingBox* local = mesh_cache.bounds_for(part.primitive);
            if (local == nullptr) continue;
            const BoundingBox transformed = transformed_bounds(
                *local, part_transform(part.transform));
            if (!has_bounds) {
                bounds = transformed;
                has_bounds = true;
                continue;
            }
            bounds.min.x = std::min(bounds.min.x, transformed.min.x);
            bounds.min.y = std::min(bounds.min.y, transformed.min.y);
            bounds.min.z = std::min(bounds.min.z, transformed.min.z);
            bounds.max.x = std::max(bounds.max.x, transformed.max.x);
            bounds.max.y = std::max(bounds.max.y, transformed.max.y);
            bounds.max.z = std::max(bounds.max.z, transformed.max.z);
        }
        if (has_bounds) {
            ::Vector3 anchor{
                (bounds.min.x + bounds.max.x) * 0.5F,
                (bounds.min.y + bounds.max.y) * 0.5F,
                (bounds.min.z + bounds.max.z) * 0.5F};
            if (framing.anchor == AssetAnchor::BottomCenter) anchor.y = bounds.min.y;
            else if (framing.anchor == AssetAnchor::Custom) {
                anchor = {framing.custom_anchor.x, framing.custom_anchor.y,
                          framing.custom_anchor.z};
            }
            camera.target = anchor;
            ::Vector3 direction = Vector3Subtract(camera.position, camera.target);
            if (Vector3Length(direction) < 0.001F) direction = {0.0F, 0.0F, 1.0F};
            direction = Vector3Normalize(direction);
            const float width = bounds.max.x - bounds.min.x;
            const float height = bounds.max.y - bounds.min.y;
            const float depth = bounds.max.z - bounds.min.z;
            const float extent = std::max({width, height, depth, 0.1F}) *
                                 framing.padding;
            if (camera.projection == CAMERA_ORTHOGRAPHIC) {
                camera.fovy = std::max(1.0F, extent);
            } else {
                constexpr float radians = 3.14159265358979323846F / 180.0F;
                const float half_fov = std::max(0.5F, camera.fovy * radians * 0.5F);
                const float distance = std::max(1.0F, extent * 0.5F / std::tan(half_fov));
                camera.position = Vector3Add(camera.target,
                                             Vector3Scale(direction, distance));
            }
        }
    }
    return camera;
}

// Prepare offscreen passes before entering either the window or PNG target.
// The mask includes dark occluders so hidden lamps never bleed through.
void PrimitiveMeshCache::prepare(const ModelDocument& model, const Camera3D& camera,
                                 const ViewportLighting& lighting, const ViewportEffects& effects,
                                 int width, int height) {
    set_pass(0);
    material_.maps[MATERIAL_MAP_SPECULAR].texture = {};
    const auto shader = material_.shader;
    const int ao_location = GetShaderLocation(shader, "occlusion");
    const float disabled = 0;
    SetShaderValue(shader, ao_location, &disabled, SHADER_UNIFORM_FLOAT);
    bloom_active_ = false;
    const bool has_emission = std::any_of(model.parts().begin(), model.parts().end(),
        [&](const Part& p) {
            return p.blend != BlendMode::AlphaBlend &&
                   p.material_override.value_or(model.material_default()).emission > 0;
        });
    const auto draw_opaque = [&] {
        for (const Part& part : model.parts()) {
            if (part.blend != BlendMode::AlphaBlend)
                draw_part(part, model.material_default(), *this);
        }
    };
    if (has_emission && width > 0 && height > 0) {
        const int w = std::max(1, width / 4), h = std::max(1, height / 4);
        if (!blur_.id) blur_ = LoadShaderFromMemory(nullptr, kBloomShader);
        for (auto& target : bloom_) {
            if (target.texture.width == w && target.texture.height == h) continue;
            if (target.id) UnloadRenderTexture(target);
            target = LoadRenderTexture(w, h);
            SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(target.texture, TEXTURE_WRAP_CLAMP);
        }
        if (IsRenderTextureValid(bloom_[0]) && IsRenderTextureValid(bloom_[1]) &&
            IsShaderValid(blur_) && blur_.id != rlGetShaderIdDefault()) {
            set_pass(2);
            BeginTextureMode(bloom_[0]);
            ClearBackground(::Color{0, 0, 0, 0});
            BeginMode3D(camera);
            draw_opaque();
            EndMode3D();
            EndTextureMode();
            BeginTextureMode(bloom_[1]);
            ClearBackground(::Color{0, 0, 0, 0});
            draw_bloom(0, w, h);
            EndTextureMode();
            bloom_active_ = true;
        }
    }
    set_pass(0);
    if (effects.occlusion > 0 && width > 0 && height > 0) {
        const float scale = std::min(1.0F, 1536.0F / std::max(width, height));
        const int w = std::max(1, int(width * scale)), h = std::max(1, int(height * scale));
        if (depth_.texture.width != w || depth_.texture.height != h) {
            if (depth_.id) UnloadRenderTexture(depth_);
            depth_ = LoadRenderTexture(w, h);
        }
        if (IsRenderTextureValid(depth_)) {
            set_pass(1);
            BeginTextureMode(depth_);
            ClearBackground(::Color{255, 255, 255, 255});
            BeginMode3D(camera);
            const auto vp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
            draw_opaque();
            EndMode3D();
            EndTextureMode();
            set_pass(0);
            material_.maps[MATERIAL_MAP_SPECULAR].texture = depth_.texture;
            SetShaderValueMatrix(shader, GetShaderLocation(shader, "cameraVP"), vp);
            SetShaderValueMatrix(shader, GetShaderLocation(shader, "inverseVP"), MatrixInvert(vp));
            SetShaderValue(shader, ao_location, &effects.occlusion, SHADER_UNIFORM_FLOAT);
        }
    }
    if (effects.cast_shadow <= 0 || model.empty()) return;
    if (!shadow_.id) shadow_ = LoadRenderTexture(1536, 1536);
    if (!IsRenderTextureValid(shadow_)) return;

    // Fit a square sun camera to a bounding sphere, independent of view yaw.
    BoundingBox bounds{};
    bool first = true;
    for (const auto& part : model.parts()) {
        const auto* local = bounds_for(part.primitive);
        if (!local) continue;
        const auto b = transformed_bounds(*local, part_transform(part.transform));
        bounds.min = first ? b.min : Vector3Min(bounds.min, b.min);
        bounds.max = first ? b.max : Vector3Max(bounds.max, b.max);
        first = false;
    }
    const auto center = Vector3Scale(Vector3Add(bounds.min, bounds.max), 0.5F);
    const float span = std::max(0.1F, Vector3Distance(bounds.min, bounds.max) * 1.03F);
    const ::Vector3 sun{lighting.direction.x, lighting.direction.y, lighting.direction.z};
    const ::Vector3 up = std::abs(sun.y) > 0.98F ? ::Vector3{0, 0, 1} : ::Vector3{0, 1, 0};
    const Camera3D light{Vector3Add(center, Vector3Scale(sun, span)), center, up,
                         span, CAMERA_ORTHOGRAPHIC};
    set_pass(1);
    BeginTextureMode(shadow_);
    ClearBackground(::Color{255, 255, 255, 255});
    BeginMode3D(light);
    const Matrix vp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    draw_opaque();
    EndMode3D();
    EndTextureMode();
    set_pass(0, effects.cast_shadow, shadow_.texture, vp, span);
}

void PrimitiveMeshCache::draw_bloom(int pass, int width, int height) const {
    if (pass == 1 && !bloom_active_) return;
    const auto texture = bloom_[pass].texture;
    const float step = 0.0047F;
    const float stride[2] = {pass == 0 ? step * texture.height / texture.width : 0,
                             pass == 1 ? step : 0};
    BeginShaderMode(blur_);
    SetShaderValue(blur_, GetShaderLocation(blur_, "strideUV"), stride, SHADER_UNIFORM_VEC2);
    // Replace on the intermediate pass, screen-blend on the final pass.
    // RGB is premultiplied and alpha covers the brightest channel.
    rlSetBlendFactorsSeparate(RL_ONE, pass ? RL_ONE_MINUS_SRC_COLOR : RL_ZERO,
                              RL_ONE, pass ? RL_ONE_MINUS_SRC_ALPHA : RL_ZERO,
                              RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    DrawTexturePro(texture, {0, 0, float(texture.width), -float(texture.height)},
                   {0, 0, float(width), float(height)}, {}, 0, ::Color{255, 255, 255, 255});
    EndBlendMode();
    EndShaderMode();
}

void draw_viewport_contents(const ModelDocument& model, const Camera3D& camera,
                            bool orbiting, const ViewportLighting& lighting,
                            const ViewportEffects& effects,
                            const std::string& error, bool transparent,
                            const SelectionState& selection, bool interactive_ui,
                            const PrimitiveMeshCache& mesh_cache) {
    ClearBackground(transparent ? ::Color{0, 0, 0, 0} : ::Color{24, 27, 32, 255});
    BeginMode3D(camera);
    if (!transparent) {
        DrawGrid(20, 1.0F);
        DrawLine3D({}, {2.0F, 0.0F, 0.0F}, ::Color{230, 41, 55, 255});
        DrawLine3D({}, {0.0F, 2.0F, 0.0F}, ::Color{0, 228, 48, 255});
        DrawLine3D({}, {0.0F, 0.0F, 2.0F}, ::Color{0, 121, 241, 255});
        const ::Vector3 sun_origin{0.0F, 0.75F, 0.0F};
        const ::Vector3 sun_tip{sun_origin.x + lighting.direction.x * 2.5F,
                                sun_origin.y + lighting.direction.y * 2.5F,
                                sun_origin.z + lighting.direction.z * 2.5F};
        DrawLine3D(sun_origin, sun_tip, ::Color{255, 220, 90, 220});
        DrawSphere(sun_tip, 0.12F, ::Color{255, 220, 90, 255});
    }
    mesh_cache.set_frame(lighting, camera.position);
    draw_contact_shadows(model, effects);
    draw_silhouette_outlines(model, effects, mesh_cache);
    // Keep opaque/cutout depth writes ahead of alpha-blended parts. The
    // document order remains the deterministic tie-breaker for translucent
    // assets; authors can order those parts back-to-front when needed.
    for (const Part& part : model.parts()) {
        if (part.blend == BlendMode::AlphaBlend) continue;
        draw_part(part, model.material_default(), mesh_cache);
    }
    for (const Part& part : model.parts()) {
        if (part.blend != BlendMode::AlphaBlend) continue;
        draw_part(part, model.material_default(), mesh_cache);
    }
    if (interactive_ui && selection.kind != SelectionKind::None) {
        for (const Part& part : model.parts()) {
            if (selection_contains(selection, part)) {
                draw_selection_bounds(part, mesh_cache, ::Color{255, 220, 90, 255});
            }
        }
    }
    EndMode3D();
    mesh_cache.draw_bloom(1, GetScreenWidth(), GetScreenHeight());
    if (!transparent && interactive_ui) {
        DrawText(orbiting ? "drag: orbit   wheel: zoom" : "fixed camera", 12, 10, 16,
                 ::Color{190, 196, 205, 255});
        draw_inspector(model, selection);
        draw_status_bar(model, selection, error, orbiting);
    } else if (!transparent) {
        DrawText(orbiting ? "drag: orbit   wheel: zoom" : "fixed camera", 12, 10, 16,
                 ::Color{190, 196, 205, 255});
    }
}

void draw_viewport_frame(const ModelDocument& model, const Camera3D& camera,
                         bool orbiting, const ViewportLighting& lighting,
                         const ViewportEffects& effects,
                         const std::string& error, bool transparent,
                         const SelectionState& selection, bool interactive_ui,
                         PrimitiveMeshCache& mesh_cache) {
    BeginDrawing();
    mesh_cache.prepare(model, camera, lighting, effects, GetScreenWidth(), GetScreenHeight());
    draw_viewport_contents(model, camera, orbiting, lighting, effects, error, transparent,
                           selection, interactive_ui, mesh_cache);
    EndDrawing();
}

int run_capture(const LiveAppOptions& options) {
    if (!options.screenshot_path || options.screenshot_path->extension() != ".png") {
        std::fprintf(stderr, "CAPTURE: output must have a .png extension\n");
        return 2;
    }

    const std::filesystem::path parent = options.screenshot_path->has_parent_path()
        ? options.screenshot_path->parent_path()
        : std::filesystem::path{"."};
    std::error_code filesystem_error;
    if (!std::filesystem::is_directory(parent, filesystem_error)) {
        std::fprintf(stderr, "CAPTURE: output parent is not an existing directory: %s\n",
                     parent.string().c_str());
        return 1;
    }
    if (options.captures_directory &&
        !std::filesystem::is_directory(*options.captures_directory, filesystem_error)) {
        std::fprintf(stderr, "CAPTURE: capture directory is not an existing directory: %s\n",
                     options.captures_directory->string().c_str());
        return 1;
    }

    std::ifstream input(options.source_path, std::ios::binary);
    if (!input) {
        std::fprintf(stderr, "CAPTURE: cannot read source: %s\n",
                     options.source_path.string().c_str());
        return 1;
    }
    std::fprintf(stderr, "CAPTURE: source read\n");

    ModelDocument model;
    const EvaluationResult result = Interpreter{}.evaluate_file(options.source_path, model);
    if (!result) {
        std::fprintf(stderr, "CAPTURE: source evaluation failed: %s\n",
                     concise_diagnostic(result).c_str());
        return 1;
    }
    std::fprintf(stderr, "CAPTURE: source evaluated (%zu parts)\n", model.size());

    // Capture owns no watcher or worker and never polls window, keyboard, or mouse
    // state. Its complete input is the single source snapshot above. A render
    // texture is used for every capture so --transparent reads the RGBA texture
    // itself instead of the window framebuffer, whose alpha is driver-dependent.
    InitWindow(options.width, options.height, "3dshit render");
    if (!IsWindowReady()) {
        std::fprintf(stderr, "CAPTURE: window initialization failed\n");
        return 1;
    }
    PrimitiveMeshCache mesh_cache;
    if (!mesh_cache.initialize()) {
        std::fprintf(stderr, "CAPTURE: renderer initialization failed\n");
        CloseWindow();
        return 1;
    }
    RenderTexture2D target = LoadRenderTexture(options.width, options.height);
    if (!IsRenderTextureValid(target)) {
        std::fprintf(stderr, "CAPTURE: render target initialization failed\n");
        mesh_cache.unload();
        CloseWindow();
        return 1;
    }
    const auto export_snapshot = [&](const ModelDocument& snapshot_model,
                                     ViewportCameraMode mode,
                                     const ViewportLighting& snapshot_lighting,
                                     const ViewportEffects& snapshot_effects,
                                     const ViewportCameraState& snapshot_camera,
                                     const AssetFraming& snapshot_framing,
                                     const std::filesystem::path& output_path,
                                     std::string_view label) {
        const Camera3D camera = fixed_camera(mode, snapshot_camera, snapshot_framing,
                                             snapshot_model, mesh_cache);
        for (int frame = 1; frame <= 2; ++frame) {
            mesh_cache.prepare(snapshot_model, camera, snapshot_lighting, snapshot_effects,
                               options.width, options.height);
            BeginTextureMode(target);
            const SelectionState no_selection;
            draw_viewport_contents(snapshot_model, camera, false, snapshot_lighting,
                                   snapshot_effects, {}, options.transparent, no_selection,
                                   false, mesh_cache);
            EndTextureMode();
            if (label == "final") {
                std::fprintf(stderr, "CAPTURE: deterministic frame %d/2\n", frame);
            } else {
                std::fprintf(stderr, "CAPTURE: %s deterministic frame %d/2\n",
                             std::string(label).c_str(), frame);
            }
        }

        Image image = LoadImageFromTexture(target.texture);
        const bool loaded = image.data != nullptr && image.width == options.width &&
                            image.height == options.height;
        if (loaded && options.transparent) {
            // OpenGL's standard source-alpha blend stores premultiplied RGB in
            // the transparent render texture. PNG consumers expect straight
            // alpha, so restore edge RGB before export to avoid dark fringes.
            auto* pixels = static_cast<unsigned char*>(image.data);
            const std::size_t pixel_count = static_cast<std::size_t>(image.width) *
                                             static_cast<std::size_t>(image.height);
            for (std::size_t index = 0; index < pixel_count; ++index) {
                const unsigned alpha = pixels[index * 4U + 3U];
                if (alpha == 0U || alpha == 255U) continue;
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    const unsigned premultiplied = pixels[index * 4U + channel];
                    pixels[index * 4U + channel] = static_cast<unsigned char>(
                        std::min(255U, (premultiplied * 255U + alpha / 2U) / alpha));
                }
            }
        } else if (loaded) {
            auto* pixels = static_cast<unsigned char*>(image.data);
            const std::size_t pixel_count = static_cast<std::size_t>(image.width) *
                                             static_cast<std::size_t>(image.height);
            for (std::size_t index = 0; index < pixel_count; ++index) {
                pixels[index * 4U + 3U] = 255;
            }
        }
        if (loaded) ImageFlipVertical(&image);
        const bool exported = loaded && ExportImage(image, output_path.string().c_str());
        if (image.data != nullptr) UnloadImage(image);
        if (label == "final") {
            std::fprintf(stderr, "CAPTURE: export %s: %s\n",
                         exported ? "succeeded" : "failed",
                         output_path.string().c_str());
        } else {
            std::fprintf(stderr, "CAPTURE: %s %s: %s\n",
                         std::string(label).c_str(),
                         exported ? "export succeeded" : "export failed",
                         output_path.string().c_str());
        }
        return exported;
    };

    bool exported = export_snapshot(model, *result.camera_mode, *result.lighting,
                                    *result.effects,
                                    *result.camera, *result.framing,
                                    *options.screenshot_path, "final");
    if (exported && options.captures_directory) {
        std::ofstream manifest(*options.captures_directory / "manifest.json");
        if (!manifest) {
            std::fprintf(stderr, "CAPTURE: cannot write capture manifest\n");
            exported = false;
        } else {
            manifest << "{\"schemaVersion\":1,\"captures\":[";
            for (std::size_t index = 0; index < result.captures.size(); ++index) {
                if (index != 0) manifest << ',';
                std::ostringstream filename;
                filename << "capture-" << std::setw(3) << std::setfill('0') << index << ".png";
                const std::filesystem::path capture_path =
                    *options.captures_directory / filename.str();
                const CaptureSnapshot& snapshot = result.captures[index];
                if (!export_snapshot(snapshot.model, snapshot.camera_mode, snapshot.lighting,
                                     snapshot.effects,
                                     snapshot.camera, snapshot.framing, capture_path,
                                     filename.str())) {
                    exported = false;
                    break;
                }
                manifest << "{\"index\":" << index << ",\"file\":\""
                         << filename.str() << "\",\"parts\":" << snapshot.model.size()
                         << ",\"camera\":\""
                         << viewport_camera_mode_name(snapshot.camera_mode) << "\"}";
            }
            manifest << "]}\n";
        }
    }
    UnloadRenderTexture(target);
    mesh_cache.unload();
    CloseWindow();
    return exported ? 0 : 1;
}

}  // namespace

int run_live_app(const LiveAppOptions& options) {
    if (options.source_path.empty() ||
        options.width < kMinimumViewportDimension ||
        options.width > kMaximumViewportDimension ||
        options.height < kMinimumViewportDimension ||
        options.height > kMaximumViewportDimension) {
        std::fprintf(stderr, "3dshit: viewport dimensions must be in [%d,%d]\n",
                     kMinimumViewportDimension, kMaximumViewportDimension);
        return 2;
    }
    if (options.once) return run_capture(options);

    InitWindow(options.width, options.height, "3dshit live");
    SetTargetFPS(60);
    PrimitiveMeshCache mesh_cache;
    if (!mesh_cache.initialize()) {
        TraceLog(LOG_ERROR, "LIVE: renderer initialization failed");
        CloseWindow();
        return 1;
    }

    Camera3D camera{};
    camera.target = {0.0F, 0.75F, 0.0F};
    camera.up = {0.0F, 1.0F, 0.0F};
    camera.fovy = 45.0F;
    camera.projection = CAMERA_PERSPECTIVE;
    float yaw = 0.75F, pitch = 0.45F, distance = 9.0F;
    MouseGesture mouse_gesture;
    update_orbit(camera, yaw, pitch, distance, mouse_gesture, false);

    FileWatcher watcher(options.source_path);
    ModelDocument model;
    EvaluationWorker evaluator(EvaluationWorker::EvaluateFileWithCancellation{
        [](const std::filesystem::path& path, ModelDocument& candidate,
           const CancellationToken& cancellation) {
            return Interpreter{}.evaluate_file(path, candidate, cancellation);
        }});
    std::string error;
    bool valid = false;
    ViewportCameraMode camera_mode = ViewportCameraMode::OrbitPerspective;
    ViewportLighting lighting;
    ViewportEffects effects;
    SelectionState selection;
    camera.projection = viewport_camera_is_orthographic(camera_mode)
        ? CAMERA_ORTHOGRAPHIC
        : CAMERA_PERSPECTIVE;
    camera.fovy = viewport_camera_default_fovy(camera_mode);
    std::string last_read_error;

    while (!WindowShouldClose()) {
        std::string read_error;
        if (auto snapshot = watcher.poll(&read_error)) {
            last_read_error.clear();
            const std::uint64_t generation = evaluator.submit_file(options.source_path);
            TraceLog(LOG_INFO, "LIVE: generation %llu queued",
                     static_cast<unsigned long long>(generation));
        } else if (!read_error.empty()) {
            error = "read: " + read_error;
            if (read_error != last_read_error) {
                const std::uint64_t generation = evaluator.invalidate();
                TraceLog(LOG_WARNING, "LIVE: generation %llu read failed: %s",
                         static_cast<unsigned long long>(generation), read_error.c_str());
                last_read_error = read_error;
            }
        }

        if (auto completion = evaluator.poll()) {
            if (completion->result.ok()) {
                model.swap(completion->model); // Apply only between rendered frames.
                const ViewportCameraMode next_mode = *completion->result.camera_mode;
                const ViewportLighting next_lighting = *completion->result.lighting;
                const ViewportEffects next_effects = *completion->result.effects;
                const bool was_orthographic = viewport_camera_is_orthographic(camera_mode);
                const bool is_orthographic = viewport_camera_is_orthographic(next_mode);
                if (was_orthographic != is_orthographic) {
                    camera.fovy = viewport_camera_default_fovy(next_mode);
                }
                camera.projection = is_orthographic ? CAMERA_ORTHOGRAPHIC
                                                    : CAMERA_PERSPECTIVE;
                camera_mode = next_mode;
                lighting = next_lighting;
                effects = next_effects;
                if (!completion->result.dependencies.empty()) {
                    watcher.set_paths(completion->result.dependencies);
                }
                selection.clear();
                error.clear();
                valid = true;
                TraceLog(LOG_INFO, "LIVE: generation %llu committed (%llu parts)",
                         static_cast<unsigned long long>(completion->generation),
                         static_cast<unsigned long long>(model.size()));
            } else {
                error = concise_diagnostic(completion->result);
                TraceLog(LOG_WARNING, "LIVE: generation %llu rejected: %s",
                         static_cast<unsigned long long>(completion->generation), error.c_str());
            }
        }

        const bool orbiting = viewport_camera_is_orbiting(camera_mode);
        const int interactive_right = selection.kind == SelectionKind::None
            ? GetScreenWidth()
            : GetScreenWidth() - kInspectorWidth;
        const ::Vector2 mouse_position = GetMousePosition();
        const bool started_in_viewport =
            mouse_position.x >= 0.0F && mouse_position.x < static_cast<float>(interactive_right) &&
            mouse_position.y >= 0.0F &&
            mouse_position.y < static_cast<float>(GetScreenHeight() - kStatusBarHeight);
        if (orbiting) {
            update_orbit(camera, yaw, pitch, distance, mouse_gesture, started_in_viewport);
        } else {
            update_mouse_gesture(mouse_gesture, started_in_viewport);
        }

        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && mouse_gesture.active) {
            if (mouse_gesture.started_in_viewport && !mouse_gesture.dragged) {
                const auto picked = pick_part(model, camera, GetMousePosition(), mesh_cache);
                if (!picked) {
                    selection.clear();
                } else {
                    const Part* part = model.find(picked->part_id);
                    if (part == nullptr) {
                        selection.clear();
                    } else if (mouse_gesture.select_group &&
                               !part->group_path.empty()) {
                        selection.kind = SelectionKind::Group;
                        selection.part_id = 0;
                        selection.group_path = part->group_path;
                        selection.collision = picked->collision;
                    } else {
                        selection.kind = SelectionKind::Part;
                        selection.part_id = part->id;
                        selection.group_path.clear();
                        selection.collision = picked->collision;
                    }
                }
            }
            mouse_gesture.active = false;
        }
        draw_viewport_frame(model, camera, orbiting, lighting, effects, error,
                            options.transparent,
                            selection, true, mesh_cache);
    }

    mesh_cache.unload();
    CloseWindow();
    return valid ? 0 : 1;
}

}  // namespace threedshit
