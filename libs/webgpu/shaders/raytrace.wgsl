
struct Triangle {
    p0: vec4<f32>,
    p1: vec4<f32>,
    p2: vec4<f32>,

    n0: vec4<f32>,
    n1: vec4<f32>,
    n2: vec4<f32>,

    faceNormal: vec4<f32>,

    diffuse: vec4<f32>,
    specular: vec4<f32>,

    params: vec4<f32>,
}

struct LightSample {
    positionIntensity: vec4<f32>,
    colour: vec4<f32>,
}

struct CameraData {
    origin: vec4<f32>,
    right: vec4<f32>,
    up: vec4<f32>,
    forward: vec4<f32>,

    viewport: vec4<f32>,
    counts: vec4<f32>,
    background: vec4<f32>,
}

struct TriangleHit {
    distance: f32,
    u: f32,
    v: f32,
    valid: bool,
}

@group(0) @binding(0)
var<storage, read> triangles: array<Triangle>;

@group(0) @binding(1)
var<storage, read> lights: array<LightSample>;

@group(0) @binding(2)
var<uniform> camera: CameraData;


// ------------------------------------------------------------
// Full-screen triangle
// ------------------------------------------------------------

struct VertexOutput {
    @builtin(position) position: vec4<f32>,
}

@vertex
fn vertexMain(
    @builtin(vertex_index) vertexIndex: u32
) -> VertexOutput {

    var positions = array<vec2<f32>, 3>(
        vec2<f32>(-1.0, -1.0),
        vec2<f32>( 3.0, -1.0),
        vec2<f32>(-1.0,  3.0)
    );

    var output: VertexOutput;

    output.position = vec4<f32>(
        positions[vertexIndex],
        0.0,
        1.0
    );

    return output;
}


// ------------------------------------------------------------
// Ray / triangle intersection
// Moller-Trumbore algorithm
// ------------------------------------------------------------

fn intersectTriangle(
    origin: vec3<f32>,
    direction: vec3<f32>,
    triangle: Triangle
) -> TriangleHit {

    let edge1 = triangle.p1.xyz - triangle.p0.xyz;
    let edge2 = triangle.p2.xyz - triangle.p0.xyz;

    let p = cross(direction, edge2);

    let determinant = dot(edge1, p);

    if (abs(determinant) < 0.000001) {
        return TriangleHit(0.0, 0.0, 0.0, false);
    }

    let inverseDeterminant = 1.0 / determinant;

    let tVector = origin - triangle.p0.xyz;

    let u = dot(tVector, p) * inverseDeterminant;

    if (u < 0.0 || u > 1.0) {
        return TriangleHit(0.0, 0.0, 0.0, false);
    }

    let q = cross(tVector, edge1);

    let v = dot(direction, q) * inverseDeterminant;

    if (v < 0.0 || u + v > 1.0) {
        return TriangleHit(0.0, 0.0, 0.0, false);
    }

    let distance = dot(edge2, q) * inverseDeterminant;

    if (distance <= 0.001) {
        return TriangleHit(0.0, 0.0, 0.0, false);
    }

    return TriangleHit(distance, u, v, true);
}


// ------------------------------------------------------------
// Shadow test
// ------------------------------------------------------------

fn isOccluded(
    origin: vec3<f32>,
    direction: vec3<f32>,
    maxDistance: f32
) -> bool {

    let triangleCount = u32(camera.counts.x);

    for (var i = 0u; i < triangleCount; i = i + 1u) {

        let hit = intersectTriangle(
            origin,
            direction,
            triangles[i]
        );

        if (
            hit.valid &&
            hit.distance > 0.001 &&
            hit.distance < maxDistance - 0.002
        ) {
            return true;
        }
    }

    return false;
}


// ------------------------------------------------------------
// Fragment shader: one ray per pixel
// ------------------------------------------------------------

@fragment
fn fragmentMain(
    @builtin(position) pixel: vec4<f32>
) -> @location(0) vec4<f32> {

    let triangleCount = u32(camera.counts.x);

    // Generate a camera ray from the pixel position.
    let screenX = pixel.x - camera.viewport.x * 0.5;

    let screenY = camera.viewport.y * 0.5 - pixel.y;

    let rayOrigin = camera.origin.xyz;

    let rayDirection = normalize(
        screenX * camera.right.xyz +
        screenY * camera.up.xyz +
        camera.viewport.z * camera.forward.xyz
    );

    // No geometry: return the background.
    if (triangleCount == 0u) {
        return vec4<f32>(camera.background.xyz, 1.0);
    }

    // --------------------------------------------------------
    // Find closest intersection
    // --------------------------------------------------------

    var closestDistance = camera.viewport.w;

    var closestHit = TriangleHit(
        0.0,
        0.0,
        0.0,
        false
    );

    var closestTriangle = triangles[0];

    for (var i = 0u; i < triangleCount; i = i + 1u) {

        let hit = intersectTriangle(
            rayOrigin,
            rayDirection,
            triangles[i]
        );

        if (hit.valid && hit.distance < closestDistance) {

            closestDistance = hit.distance;

            closestHit = hit;

            closestTriangle = triangles[i];
        }
    }

    // --------------------------------------------------------
    // Background
    // --------------------------------------------------------

    if (!closestHit.valid) {
        return vec4<f32>(camera.background.xyz, 1.0);
    }

    // --------------------------------------------------------
    // Calculate hit information
    // --------------------------------------------------------

    let hitPosition =
        rayOrigin + rayDirection * closestDistance;

    let w = 1.0 - closestHit.u - closestHit.v;

    var normal = closestTriangle.faceNormal.xyz;

    // Interpolate vertex normals for smooth shading.
    if (closestTriangle.params.z > 0.5) {

        normal = normalize(
            w * closestTriangle.n0.xyz +
            closestHit.u * closestTriangle.n1.xyz +
            closestHit.v * closestTriangle.n2.xyz
        );
    }

    // Make the normal face towards the camera.
    if (dot(normal, rayDirection) > 0.0) {
        normal = -normal;
    }

    let viewDirection = -rayDirection;

    let baseColour = closestTriangle.diffuse.xyz;

    // --------------------------------------------------------
    // Emissive material
    // --------------------------------------------------------

    if (closestTriangle.params.w > 0.5) {
        return vec4<f32>(baseColour, 1.0);
    }

    // --------------------------------------------------------
    // Ambient lighting
    // --------------------------------------------------------

    var colour =
        baseColour * closestTriangle.params.x;

    // --------------------------------------------------------
    // Direct lighting and shadows
    // --------------------------------------------------------

    let lightCount = u32(camera.counts.y);

    for (var i = 0u; i < lightCount; i = i + 1u) {

        let light = lights[i];

        let toLight =
            light.positionIntensity.xyz - hitPosition;

        let distanceToLight = length(toLight);

        if (distanceToLight <= 0.00001) {
            continue;
        }

        let lightDirection =
            toLight / distanceToLight;

        // Shadow ray.
        let shadowOrigin =
            hitPosition + normal * 0.002;

        if (isOccluded(
            shadowOrigin,
            lightDirection,
            distanceToLight
        )) {
            continue;
        }

        // Diffuse component.
        let diffuseStrength =
            max(dot(normal, lightDirection), 0.0);

        // Specular component.
        let reflectedLight =
            reflect(-lightDirection, normal);

        let specularStrength = pow(
            max(dot(reflectedLight, viewDirection), 0.0),
            max(closestTriangle.params.y, 1.0)
        );

        // Distance attenuation.
        let attenuation =
            light.positionIntensity.w /
            (12.5663706 * distanceToLight * distanceToLight + 1.0);

        let diffuseColour =
            diffuseStrength * baseColour;

        let specularColour =
            specularStrength * closestTriangle.specular.xyz;

        colour +=
            (diffuseColour + specularColour) *
            light.colour.xyz *
            attenuation;
    }

    return vec4<f32>(
        clamp(colour, vec3<f32>(0.0), vec3<f32>(1.0)),
        1.0
    );
}
