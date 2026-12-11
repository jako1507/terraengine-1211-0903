#pragma once
// TERRA Engine - GL_DEPTH_COMPONENT24 soya xaritasi + PCF
#include <GLES3/gl32.h>
#include "math/TerraMath.h"
#include "assets/ModelLoader.h"

namespace terra {
class ShadowMap {
public:
    bool init(int size = 2048);
    void destroy();
    void begin(const Mat4& lightVP);
    void draw(const Mat4& model, const Mesh& mesh);
    void end();
    GLuint depthTexture() const { return tex_; }
    GLuint program() const { return prog_; }
    int size() const { return size_; }
    const Mat4& lightVP() const { return vp_; }
private:
    GLuint fbo_ = 0, tex_ = 0, prog_ = 0, vao_ = 0;
    GLint uVP_ = -1, uModel_ = -1;
    int size_ = 0;
    Mat4 vp_;
};
}
