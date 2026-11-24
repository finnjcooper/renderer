struct VertexOutput {
    @builtin(position) position: vec4<f32>,
    @location(0) colour: vec3<f32>,
};

@vertex
fn vertexMain(
    @location(0) position: vec3<f32>,
    @location(1) colour: vec3<f32>
) -> VertexOutput {

    var output: VertexOutput;

    output.position = vec4<f32>(
        position.x,
        position.y,
        position.z,
        1.0
    );

    output.colour = colour;

    return output;
}

@fragment
fn fragmentMain(
    input: VertexOutput
) -> @location(0) vec4<f32> {

    return vec4<f32>(
        input.colour,
        1.0
    );
}
