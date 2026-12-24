// Position.w is an authored displacement limit in mesh units. Zero anchors a
// vertex; the sign selects slow bending (+) or a travelling fabric wave (-).
highp vec3 windPosition(highp mat4 model, highp vec3 position, highp float weight, highp vec4 wind)
{
    highp vec3 world = (model * vec4(position, 1.0)).xyz;
    if (weight == 0.0 || wind.z <= 0.0)
        return world;

    highp float along = dot(world.xy, wind.xy);
    highp float gust = sin(0.41 * along + 0.23 * world.z - 1.6 * wind.w);
    highp float ripple = weight < 0.0 ? sin(6.0 * along + 8.0 * world.z - 8.2 * wind.w) :
                                        sin(1.31 * along + 0.92 * world.z - 3.4 * wind.w);
    highp float bend = weight < 0.0 ? 0.31 + 0.28 * gust + 0.41 * ripple :
                                      0.24 + 0.54 * gust + 0.22 * ripple;

    // The loader expands each local axis by abs(weight). Its transformed AABB
    // grows by each row's L1 norm, so even shear and mirrored scales are safe.
    highp mat3 rows = transpose(mat3(model));
    highp float scale = sqrt(min(dot(rows[0], rows[0]), dot(rows[1], rows[1])));
    world.xy += wind.xy * (min(wind.z, 1.0) * abs(weight) * scale * bend);
    return world;
}
