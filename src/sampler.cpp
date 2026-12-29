// SPDX-License-Identifier: MIT
#include "images.hpp"
#include "resample.hpp"
#include <glad/glad.h>
#include <algorithm>
#include <cstdio>
#include <tuple>

namespace sprig {
namespace {
// EUI samples imported textures with its own bilinear sampler. Render the
// visible rectangle to a one-texel-per-pixel texture before handing it over.
const char* vertex = R"(#version 330 core
void main() {
    vec2 p = vec2(gl_VertexID == 1 ? 3 : -1, gl_VertexID == 2 ? 3 : -1);
    gl_Position = vec4(p, 0, 1);
}
)";

const char* fragment = R"(#version 330 core
uniform sampler2D photo, kernel;
uniform int pass, rowStart;
uniform vec2 origin, extent;
out vec4 result;

vec4 linearPixel(ivec2 p) {
    vec4 c = texelFetch(photo, p, 0);
    vec3 rgb = mix(pow((c.rgb + .055) / 1.055, vec3(2.4)), c.rgb / 12.92,
                   lessThanEqual(c.rgb, vec3(.04045)));
    return vec4(rgb * c.a, c.a);
}
vec4 displayPixel(vec4 c) {
    if (c.a < .5 / 255.) return vec4(0);
    vec3 rgb = clamp(c.rgb / c.a, 0., 1.);
    return vec4(mix(1.055 * pow(rgb, vec3(1./2.4)) - .055, rgb * 12.92,
                    lessThanEqual(rgb, vec3(.0031308))), c.a);
}
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    if (pass == 2) {
        result = linearPixel(p);
        return;
    }
    if (pass == 3) {
        result = displayPixel(texture(photo, (origin + gl_FragCoord.xy) / extent));
        return;
    }
    if (pass == 4) {
        // Magnification only needs level zero. Interpolate the four visible
        // neighbors directly instead of building a full-resolution pyramid.
        ivec2 last = textureSize(photo, 0) - 1;
        vec2 uv = (origin + gl_FragCoord.xy) * vec2(last + 1) / extent - .5;
        uv = clamp(uv, vec2(0), vec2(last));
        ivec2 a = ivec2(uv), b = min(a + 1, last);
        vec2 t = fract(uv);
        vec4 top = mix(linearPixel(a), linearPixel(ivec2(b.x,a.y)), t.x);
        vec4 bottom = mix(linearPixel(ivec2(a.x,b.y)), linearPixel(b), t.x);
        result = displayPixel(mix(top, bottom, t.y));
        return;
    }
    bool horizontal = pass == 0;
    int index = horizontal ? p.x : p.y;
    ivec4 span = ivec4(texelFetch(kernel, ivec2(0, index), 0));
    vec4 sum = vec4(0), weights = vec4(0);
    vec4 lo = vec4(1), hi = vec4(0);
    for (int i = 0; i < span.y; ++i) {
        if ((i & 3) == 0) weights = texelFetch(kernel, ivec2(1 + i/4, index), 0);
        int k = span.x + i;
        vec4 c = horizontal ? linearPixel(ivec2(k, p.y + rowStart))
                            : texelFetch(photo, ivec2(p.x, k - rowStart), 0);
        sum += c * weights[i & 3];
        if (k == span.z || k == span.w) {
            lo = min(lo, c);
            hi = max(hi, c);
        }
    }
    // Suppress overshoot at hard edges when enlarging. A reduced pixel needs
    // its whole footprint, so it must not be clamped to two neighbors.
    if (span.z >= 0) sum = clamp(sum, lo, hi);
    result = horizontal ? sum : displayPixel(sum);
}
)";

GLuint makeProgram() {
    GLuint program = glCreateProgram();
    auto attach = [&](GLenum kind, const char* code) {
        GLuint shader = glCreateShader(kind);
        glShaderSource(shader, 1, &code, nullptr);
        glCompileShader(shader);
        glAttachShader(program, shader);
        glDeleteShader(shader);
    };
    attach(GL_VERTEX_SHADER, vertex);
    attach(GL_FRAGMENT_SHADER, fragment);
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024]{};
        glGetProgramInfoLog(program, sizeof log, nullptr, log);
        std::fprintf(stderr, "Photo filter unavailable: %s\n", log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

// The render backend caches GL state. Leave every binding and switch as it
// was, including on an incomplete framebuffer or an unsupported driver.
struct State {
    static constexpr GLenum switches[] = {GL_BLEND, GL_SCISSOR_TEST, GL_DEPTH_TEST, GL_CULL_FACE,
                                          GL_STENCIL_TEST, GL_FRAMEBUFFER_SRGB, GL_DITHER};
    GLboolean enabled[std::size(switches)], colors[4];
    GLint viewport[4], program, vao, framebuffer, active, textures[2], samplers[2], pbo, row;
    State() {
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH, &row);
        glGetBooleanv(GL_COLOR_WRITEMASK, colors);
        for (int i = 0; i < 2; ++i) {
            glActiveTexture(GL_TEXTURE0+i);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &textures[i]);
            glGetIntegeri_v(GL_SAMPLER_BINDING, i, &samplers[i]);
            glBindSampler(i, 0);
        }
        for (int i = 0; i < int(std::size(switches)); ++i) {
            enabled[i] = glIsEnabled(switches[i]);
            glDisable(switches[i]);
        }
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }
    ~State() {
        for (int i = 0; i < int(std::size(switches)); ++i)
            if (enabled[i]) glEnable(switches[i]); else glDisable(switches[i]);
        glColorMask(colors[0],colors[1],colors[2],colors[3]);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, pbo);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, row);
        for (int i = 0; i < 2; ++i) {
            glActiveTexture(GL_TEXTURE0+i);
            glBindTexture(GL_TEXTURE_2D, textures[i]);
            glBindSampler(i, samplers[i]);
        }
        glActiveTexture(active);
        glUseProgram(program);
        glBindVertexArray(vao);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    }
};

struct Surface {
    GLuint id = 0;
    int width, height;
    Surface(int w, int h, GLenum format, const float* values = nullptr):width(w),height(h) {
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, GL_RGBA, GL_FLOAT, values);
    }
    Surface(const Surface&) = delete;
    ~Surface() { glDeleteTextures(1, &id); }
};

bool sameArea(const SampleArea& a, const SampleArea& b) {
    return std::tie(a.width,a.height,a.x,a.y,a.w,a.h) == std::tie(b.width,b.height,b.x,b.y,b.w,b.h);
}
} // namespace

struct PhotoSampler::Renderer {
    GLuint program = makeProgram(), vao = 0, fbo = 0;
    std::weak_ptr<const eui::GpuImage> source;
    std::uint64_t revision = 0;
    std::unique_ptr<Surface> pyramid;
    SampleArea area{};
    bool moving = false;
    Texture filtered;

    Renderer() {
        glGenVertexArrays(1, &vao);
        glGenFramebuffers(1, &fbo);
    }
    ~Renderer() {
        glDeleteFramebuffers(1, &fbo);
        glDeleteVertexArrays(1, &vao);
        if (program) glDeleteProgram(program);
    }
    GLint location(const char* name) const { return glGetUniformLocation(program, name); }
    bool draw(GLuint input, const Surface& target, int pass) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, input);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.id, 0);
        bool ready = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        if (ready) {
            glViewport(0, 0, target.width, target.height);
            glUniform1i(location("pass"), pass);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
        return ready;
    }
    bool preview(const eui::GpuImageDescriptor& input, const Surface& output) {
        glUniform2f(location("origin"), float(area.x), float(area.y));
        glUniform2f(location("extent"), float(area.width), float(area.height));
        if (area.width >= input.width && area.height >= input.height)
            return draw(input.texture, output, 4);
        if (!pyramid) {
            // Hardware decodes sRGB before the trilinear lookup. Store premultiplied
            // colors so even the transient image doesn't bleed transparent RGB.
            auto base = std::make_unique<Surface>(input.width, input.height, GL_SRGB8_ALPHA8);
            glEnable(GL_FRAMEBUFFER_SRGB);
            bool ok = draw(input.texture, *base, 2);
            glDisable(GL_FRAMEBUFFER_SRGB);
            if (!ok) return false;
            glBindTexture(GL_TEXTURE_2D, base->id);
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            pyramid = std::move(base);
        }
        return draw(pyramid->id, output, 3);
    }
    bool filter(GLuint input, const Surface& output, const LanczosAxis& axis, int pass) {
        // Each row has a span header followed by four coefficients per texel.
        int columns = 1 + (axis.widest+3)/4;
        std::vector<float> table(std::size_t(columns)*4*axis.spans.size());
        for (int j = 0; j < int(axis.spans.size()); ++j) {
            const auto span = axis.spans[j];
            auto row = table.data() + j*columns*4;
            row[0] = float(span.first);
            row[1] = float(span.count);
            row[2] = float(span.lower);
            row[3] = float(span.upper);
            std::copy_n(axis.weights.data()+span.offset, span.count, row+4);
        }
        glActiveTexture(GL_TEXTURE1);
        Surface kernel(columns, int(axis.spans.size()), GL_RGBA32F, table.data());
        return draw(input, output, pass);
    }
    bool lanczos(const eui::GpuImageDescriptor& input, const Surface& output) {
        LanczosAxis x(input.width, area.width, area.x, area.w);
        LanczosAxis y(input.height, area.height, area.y, area.h);
        const int first = y.spans.front().first;
        const auto last = y.spans.back();
        Surface intermediate(area.w, last.first+last.count-first, GL_RGBA16F);
        glUniform1i(location("rowStart"), first);
        return filter(input.texture, intermediate, x, 0) && filter(intermediate.id, output, y, 1);
    }
    Texture render(const Texture& texture) {
        if (!program) return {};
        State guard;
        glUseProgram(program);
        glBindVertexArray(vao);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glUniform1i(location("photo"), 0);
        glUniform1i(location("kernel"), 1);
        glActiveTexture(GL_TEXTURE0);
        auto output = std::make_shared<Surface>(area.w, area.h, GL_RGBA8);
        auto d = texture->descriptor();
        if (!(moving ? preview(d, *output) : lanczos(d, *output))) return {};
        d.texture = output->id; d.width = area.w; d.height = area.h;
        return eui::image::importGpuImage(d, output);
    }
};

PhotoSampler::PhotoSampler() = default;
PhotoSampler::~PhotoSampler() = default;
void PhotoSampler::clear() {
    if (!renderer) return;
    renderer->source.reset();
    renderer->filtered.reset();
    renderer->pyramid.reset();
}
Texture PhotoSampler::sample(const Texture& source, std::uint64_t revision, SampleArea area, bool moving) {
    if (!source || area.w <= 0 || area.h <= 0) return source;
    const auto& d = source->descriptor();
    if (d.width == area.width && d.height == area.height) {
        if (!moving) clear();
        return source;
    }
    if (!renderer) renderer = std::make_unique<Renderer>();
    auto& r = *renderer;
    if (r.source.lock() != source || r.revision != revision) {
        clear();
        r.source = source;
        r.revision = revision;
    } else if (r.filtered && (!r.moving || moving) && sameArea(r.area, area)) {
        // A pan that leaves the full image visible can reuse the sharp texture.
        return r.filtered;
    }
    r.area = area;
    r.moving = moving;
    r.filtered.reset();
    if (!moving) r.pyramid.reset();
    try { r.filtered = r.render(source); }
    catch (const std::bad_alloc&) { clear(); }
    return r.filtered ? r.filtered : source;
}
} // namespace sprig
