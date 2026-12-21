uniform sampler2D screen_texture;

uniform float u_ca_intensity;
uniform float u_vignetteIntensity;
uniform vec3 u_vignetteColor;
uniform float u_flashIntensity;
uniform vec3 u_flashColor;
uniform vec4 u_previewRect;
uniform float u_glitchIntensity;
uniform float u_scanlineFlicker;
uniform float u_time;
uniform float u_alarmIntensity;
uniform vec3 u_alarmColor;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main()
{
    vec2 uv = gl_TexCoord[0].xy;
    float intensity = clamp(u_glitchIntensity, 0.0, 1.5);

    // Blocky retro pixelation + horizontal VHS tear bands
    float blockGrid = mix(320.0, 96.0, clamp(intensity * 0.75, 0.0, 1.0));
    vec2 pixUV = floor(uv * blockGrid) / blockGrid;

    float band = floor(uv.y * 28.0 + sin(u_time * 17.0) * 3.0);
    float bandRand = hash21(vec2(band, floor(u_time * 24.0)));
    float tear = step(0.68, bandRand) * (bandRand - 0.5) * 0.14 * intensity;

    vec2 sampleUV = clamp(vec2(uv.x + tear, uv.y), 0.0, 1.0);
    float caSplit = (0.008 + u_ca_intensity * 0.5 + 0.022 * intensity);
    vec3 baseCol = vec3(
        texture2D(screen_texture, clamp(sampleUV + vec2(caSplit, 0.0), 0.0, 1.0)).r,
        texture2D(screen_texture, sampleUV).g,
        texture2D(screen_texture, clamp(sampleUV - vec2(caSplit, 0.0), 0.0, 1.0)).b
    );

    // Heavy blocky RGB pixel noise ("bruit de pixel")
    float frameTick = floor(u_time * 30.0);
    float nR = hash21(pixUV * 191.0 + vec2(frameTick * 1.13, 3.7));
    float nG = hash21(pixUV * 191.0 + vec2(frameTick * 1.71, 11.3));
    float nB = hash21(pixUV * 191.0 + vec2(frameTick * 2.29, 19.9));
    vec3 rgbNoise = vec3(nR, nG, nB);
    float monoNoise = hash21(floor(uv * 240.0) + vec2(frameTick, frameTick * 0.37));
    vec3 staticCol = mix(vec3(monoNoise), rgbNoise, 0.55);

    // Corrupted bright glitch rectangles
    vec2 bigBlock = floor(uv * vec2(18.0, 12.0));
    float corruptMask = step(0.86, hash21(bigBlock + vec2(floor(u_time * 14.0), 7.0))) * intensity;
    vec3 corruptTint = vec3(
        hash21(bigBlock + 1.0),
        hash21(bigBlock + 5.0),
        hash21(bigBlock + 9.0)
    );

    vec3 color = mix(baseCol, staticCol, clamp(0.42 + intensity * 0.45, 0.0, 0.92));
    color = mix(color, corruptTint, clamp(corruptMask * 0.65, 0.0, 0.75));

    // CRT scanlines + flicker
    if (mod(gl_FragCoord.y, 3.0) < 1.5) color *= 0.78;
    color *= (1.0 - u_scanlineFlicker * 0.12 * (0.5 + 0.5 * sin(u_time * 42.0)));

    // Subtle vignette + alarm/flash support
    vec2 vig = (uv - 0.5) * vec2(1.2, 1.0);
    float vigFactor = smoothstep(0.95, 0.95 - clamp(u_vignetteIntensity, 0.0, 1.0) * 0.55, length(vig));
    color = mix(u_vignetteColor, color, vigFactor);

    if (u_flashIntensity > 0.001) color += u_flashColor * clamp(u_flashIntensity, 0.0, 1.0);
    if (u_alarmIntensity > 0.001) color += u_alarmColor * (u_alarmIntensity * 0.18);

    // Keep u_previewRect active in GLSL compiler without visible impact
    color += vec3((u_previewRect.x + u_previewRect.z) * 0.000001);

    gl_FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
