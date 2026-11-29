struct Triangle {
    p0: vec4<f32>,
    p1: vec4<f32>,
    p2: vec4<f32>,
    n0: vec4<f32>,
    n1: vec4<f32>,
    n2: vec4<f32>,
    faceNormal: vec4<f32>,
    uv0: vec4<f32>,
    uv1: vec4<f32>,
    uv2: vec4<f32>,
    diffuse: vec4<f32>,
    specular: vec4<f32>,
    params: vec4<f32>,
    optical: vec4<f32>,
    textureInfo: vec4<u32>,
    normalMapInfo: vec4<u32>,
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

struct RayPath {
    origin: vec3<f32>,
    direction: vec3<f32>,
    throughput: vec3<f32>,
    depth: u32,
}

@group(0) @binding(0)
var<storage, read> triangles: array<Triangle>;

@group(0) @binding(1)
var<storage, read> lights: array<LightSample>;

@group(0) @binding(2)
var<uniform> camera: CameraData;

@group(0) @binding(3)
var<storage, read> texturePixels: array<u32>;

@vertex
fn vertexMain(
    @builtin(vertex_index) vertexIndex: u32
) -> @builtin(position) vec4<f32> {
    let positions = array<vec2<f32>, 3>(
        vec2<f32>(-1.0, -1.0),
        vec2<f32>(3.0, -1.0),
        vec2<f32>(-1.0, 3.0)
    );
    return vec4<f32>(positions[vertexIndex], 0.0, 1.0);
}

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

fn isOccluded(
    origin: vec3<f32>,
    direction: vec3<f32>,
    maxDistance: f32
) -> bool {
    let triangleCount = u32(camera.counts.x);
    for (var i = 0u; i < triangleCount; i = i + 1u) {
        let hit = intersectTriangle(origin, direction, triangles[i]);
        if (hit.valid && hit.distance < maxDistance - 0.002) {
            return true;
        }
    }
    return false;
}

fn sampleTexture(info: vec4<u32>, uv: vec2<f32>) -> vec3<f32> {
    let width = info.y;
    let height = info.z;
    let wrappedUv = fract(uv);
    let x = min(u32(wrappedUv.x * f32(width)), width - 1u);
    let y = min(u32(wrappedUv.y * f32(height)), height - 1u);
    let pixel = texturePixels[info.x + y * width + x];
    return vec3<f32>(
        f32((pixel >> 16u) & 255u),
        f32((pixel >> 8u) & 255u),
        f32(pixel & 255u)
    ) / 255.0;
}

fn fresnel(cosine: f32, fromIor: f32, toIor: f32) -> f32 {
    let r = (fromIor - toIor) / (fromIor + toIor);
    let r0 = r * r;
    return r0 + (1.0 - r0) * pow(1.0 - abs(cosine), 5.0);
}

fn refractDirection(
    direction: vec3<f32>,
    normal: vec3<f32>,
    fromIor: f32,
    toIor: f32
) -> vec3<f32> {
    let eta = fromIor / toIor;
    let cosIncident = clamp(-dot(direction, normal), -1.0, 1.0);
    let k = 1.0 - eta * eta * (1.0 - cosIncident * cosIncident);
    if (k < 0.0) {
        return reflect(direction, normal);
    }
    return normalize(
        eta * direction +
        (eta * cosIncident - sqrt(k)) * normal
    );
}

fn shadeHit(
    triangle: Triangle,
    hit: TriangleHit,
    rayDirection: vec3<f32>,
    hitPosition: vec3<f32>
) -> vec4<f32> {
    let w = 1.0 - hit.u - hit.v;
    let uv =
        w * triangle.uv0.xy +
        hit.u * triangle.uv1.xy +
        hit.v * triangle.uv2.xy;

    var baseColour = triangle.diffuse.xyz;
    if (triangle.textureInfo.w != 0u) {
        baseColour = sampleTexture(triangle.textureInfo, uv);
    }

    var normal = triangle.faceNormal.xyz;
    if (triangle.params.z > 0.5) {
        normal = normalize(
            w * triangle.n0.xyz +
            hit.u * triangle.n1.xyz +
            hit.v * triangle.n2.xyz
        );
    }
    if (dot(normal, rayDirection) > 0.0) {
        normal = -normal;
    }
    if (triangle.normalMapInfo.w != 0u) {
        let tangentNormal =
            sampleTexture(triangle.normalMapInfo, uv) * 2.0 -
            vec3<f32>(1.0);
        normal = normalize(normal + tangentNormal);
    }

    if (triangle.params.w > 0.5) {
        return vec4<f32>(baseColour, 1.0);
    }

    let metalness = clamp(triangle.optical.z, 0.0, 1.0);
    let viewDirection = -rayDirection;
    let metallicSpecular = mix(
        triangle.specular.xyz,
        baseColour,
        metalness
    );
    var colour = baseColour * triangle.params.x * (1.0 - metalness);
    let lightCount = u32(camera.counts.y);

    if (dot(normal, viewDirection) >= 0.0) {
        for (var i = 0u; i < lightCount; i = i + 1u) {
            let light = lights[i];
            let toLight = light.positionIntensity.xyz - hitPosition;
            let distanceSquared = dot(toLight, toLight);
            if (distanceSquared <= 0.00001) {
                continue;
            }
            let distanceToLight = sqrt(distanceSquared);
            let lightDirection = toLight / distanceToLight;
            if (dot(normal, lightDirection) <= 0.0) {
                continue;
            }
            let shadowOrigin = hitPosition + normal * 0.002;
            if (isOccluded(shadowOrigin, lightDirection, distanceToLight)) {
                continue;
            }

            let diffuseStrength = max(dot(normal, lightDirection), 0.0);
            let reflectedLight = reflect(-lightDirection, normal);
            let specularStrength = pow(
                max(dot(reflectedLight, viewDirection), 0.0),
                max(triangle.params.y, 1.0)
            );
            let attenuation =
                light.positionIntensity.w /
                (12.5663706 * distanceSquared + 1.0);
            colour += (
                diffuseStrength * baseColour * (1.0 - metalness) +
                specularStrength * metallicSpecular
            ) * light.colour.xyz * attenuation;
        }
    }

    return vec4<f32>(colour, 1.0);
}

@fragment
fn fragmentMain(
    @builtin(position) pixel: vec4<f32>
) -> @location(0) vec4<f32> {
    let screenX = pixel.x - camera.viewport.x * 0.5;
    let screenY = camera.viewport.y * 0.5 - pixel.y;
    let primaryDirection = normalize(
        screenX * camera.right.xyz +
        screenY * camera.up.xyz +
        camera.viewport.z * camera.forward.xyz
    );

    var paths: array<RayPath, 31>;
    var pathCount = 1u;
    paths[0] = RayPath(camera.origin.xyz, primaryDirection, vec3<f32>(1.0), 0u);
    var radiance = vec3<f32>(0.0);
    let triangleCount = u32(camera.counts.x);

    while (pathCount > 0u) {
        pathCount -= 1u;
        let path = paths[pathCount];
        var closestDistance = camera.viewport.w;
        var closestHit = TriangleHit(0.0, 0.0, 0.0, false);
        var closestTriangle = triangles[0];

        for (var i = 0u; i < triangleCount; i = i + 1u) {
            let hit = intersectTriangle(
                path.origin,
                path.direction,
                triangles[i]
            );
            if (hit.valid && hit.distance < closestDistance) {
                closestDistance = hit.distance;
                closestHit = hit;
                closestTriangle = triangles[i];
            }
        }

        if (!closestHit.valid) {
            radiance += path.throughput * camera.background.xyz;
            continue;
        }

        let hitPosition =
            path.origin + path.direction * closestDistance;
        let hitColour = shadeHit(
            closestTriangle,
            closestHit,
            path.direction,
            hitPosition
        );

        if (closestTriangle.params.w > 0.5) {
            radiance += path.throughput * hitColour.xyz;
            continue;
        }

        let transparency = clamp(closestTriangle.optical.y, 0.0, 1.0);
        let reflectivity = clamp(closestTriangle.optical.x, 0.0, 1.0);
        let reflectiveNormal = normalize(closestTriangle.faceNormal.xyz);
        var normal = reflectiveNormal;
        let w = 1.0 - closestHit.u - closestHit.v;
        if (closestTriangle.params.z > 0.5) {
            normal = normalize(
                w * closestTriangle.n0.xyz +
                closestHit.u * closestTriangle.n1.xyz +
                closestHit.v * closestTriangle.n2.xyz
            );
        }
        if (dot(normal, path.direction) > 0.0) {
            normal = -normal;
        }
        if (closestTriangle.normalMapInfo.w != 0u) {
            let uv =
                w * closestTriangle.uv0.xy +
                closestHit.u * closestTriangle.uv1.xy +
                closestHit.v * closestTriangle.uv2.xy;
            let tangentNormal =
                sampleTexture(closestTriangle.normalMapInfo, uv) * 2.0 -
                vec3<f32>(1.0);
            normal = normalize(normal + tangentNormal);
        }

        let localWeight = (1.0 - transparency) * (1.0 - reflectivity);
        radiance += path.throughput * hitColour.xyz * localWeight;

        if (path.depth >= 4u) {
            continue;
        }

        let incident = path.direction;
        let frontFace = dot(incident, normal) < 0.0;
        let interfaceNormal = select(-normal, normal, frontFace);
        let materialIor = max(closestTriangle.optical.w, 0.0001);
        let fromIor = select(materialIor, 1.0, frontFace);
        let toIor = select(1.0, materialIor, frontFace);
        let cosine = clamp(-dot(incident, interfaceNormal), 0.0, 1.0);
        let refractionRatio = fromIor / toIor;
        let totalInternalReflection =
            refractionRatio * refractionRatio *
            (1.0 - cosine * cosine) > 1.0;
        let fresnelWeight = select(
            fresnel(cosine, fromIor, toIor),
            1.0,
            totalInternalReflection
        );
        let transmissionWeight = transparency * (1.0 - fresnelWeight);
        let reflectionWeight =
            transparency * fresnelWeight +
            (1.0 - transparency) * reflectivity;
        let reflectedDirection = normalize(reflect(incident, normal));

        if (reflectionWeight > 0.001 && pathCount < 30u) {
            paths[pathCount] = RayPath(
                hitPosition + normal * 0.002,
                reflectedDirection,
                path.throughput * reflectionWeight,
                path.depth + 1u
            );
            pathCount += 1u;
        }

        if (transmissionWeight > 0.001 && pathCount < 31u) {
            let transmittedDirection = refractDirection(
                incident,
                interfaceNormal,
                fromIor,
                toIor
            );
            paths[pathCount] = RayPath(
                hitPosition - interfaceNormal * 0.002,
                transmittedDirection,
                path.throughput * transmissionWeight,
                path.depth + 1u
            );
            pathCount += 1u;
        }
    }

    return vec4<f32>(clamp(radiance, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
