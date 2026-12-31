/* tr_rmx_shade.c: RTX Remix shader stage options and GPU texture-coordinate
 * transforms (r_novertex_colors, r_environmentMapping, r_gpu_uv_transform,
 * r_turbulentTextures, r_turbulentScale, r_turbulentShear). */
#include <stdint.h>
#include <string.h>
#include "tr_rmx.h"

#define NUM_TEXTURE_BUNDLES 2
#define AGEN_ALPHA_FOG      18

cvar_t *r_novertex_colors;
cvar_t *r_turbulentTextures;
cvar_t *r_environmentMapping;
cvar_t *r_gpu_uv_transform;
cvar_t *r_turbulentScale;
cvar_t *r_turbulentShear;

static float s_textureMatrices[NUM_TEXTURE_BUNDLES][16];
static int s_currentBundle;
static int s_gpuTexcoordsActive;
static int s_textureMatricesApplied;

static float cvar_value(const cvar_t *cvar, float defaultValue)
{
    return cvar ? cvar->value : defaultValue;
}

static void matrix_identity(float *matrix)
{
    memset(matrix, 0, sizeof(float) * 16);
    matrix[0] = 1.0f;
    matrix[5] = 1.0f;
    matrix[10] = 1.0f;
    matrix[15] = 1.0f;
}

/* Matches OpenGL's column-major texture-matrix composition so modifiers stay
 * in the order the CPU texcoord loop applies them. */
static void multiply_texture_matrix(int bundle, const float *matrix)
{
    float previous[16];
    float *destination;
    int row, column;

    if (bundle < 0 || bundle >= NUM_TEXTURE_BUNDLES)
        return;

    destination = s_textureMatrices[bundle];
    memcpy(previous, destination, sizeof(previous));
    for (row = 0; row < 4; ++row) {
        for (column = 0; column < 4; ++column) {
            destination[row * 4 + column] =
                matrix[0 * 4 + column] * previous[row * 4 + 0] +
                matrix[1 * 4 + column] * previous[row * 4 + 1] +
                matrix[2 * 4 + column] * previous[row * 4 + 2] +
                matrix[3 * 4 + column] * previous[row * 4 + 3];
        }
    }
}

static int qgl_texture_matrix_api_available(void)
{
    return qglGetIntegerv && qglMatrixMode && qglLoadIdentity && qglLoadMatrixf && qglActiveTextureARB;
}

static void clear_gl_texture_matrices(void)
{
    GLint savedMatrixMode, savedActiveTexture;
    int bundle;

    if (!qgl_texture_matrix_api_available())
        return;

    qglGetIntegerv(GL_MATRIX_MODE, &savedMatrixMode);
    qglGetIntegerv(GL_ACTIVE_TEXTURE_ARB, &savedActiveTexture);
    qglMatrixMode(GL_TEXTURE);
    for (bundle = 0; bundle < NUM_TEXTURE_BUNDLES; ++bundle) {
        qglActiveTextureARB((GLenum)(GL_TEXTURE0_ARB + bundle));
        qglLoadIdentity();
    }
    qglMatrixMode((GLenum)savedMatrixMode);
    qglActiveTextureARB((GLenum)savedActiveTexture);
    s_textureMatricesApplied = 0;
}

static void load_gl_texture_matrices(void)
{
    GLint savedMatrixMode, savedActiveTexture;
    int bundle;

    if (!qgl_texture_matrix_api_available())
        return;

    qglGetIntegerv(GL_MATRIX_MODE, &savedMatrixMode);
    qglGetIntegerv(GL_ACTIVE_TEXTURE_ARB, &savedActiveTexture);
    qglMatrixMode(GL_TEXTURE);
    for (bundle = 0; bundle < NUM_TEXTURE_BUNDLES; ++bundle) {
        qglActiveTextureARB((GLenum)(GL_TEXTURE0_ARB + bundle));
        qglLoadMatrixf(s_textureMatrices[bundle]);
    }
    qglMatrixMode((GLenum)savedMatrixMode);
    qglActiveTextureARB((GLenum)savedActiveTexture);
    s_textureMatricesApplied = 1;
}

static float texture_scroll_fraction(float value)
{
    int whole = (int)value;
    float fraction = value - (float)whole;

    return fraction < 0.0f ? fraction + 1.0f : fraction;
}

/* A smooth, periodic sine approximation for the stable GPU turbulence. */
static float texture_wobble(float cycles)
{
    float x = (texture_scroll_fraction(cycles) * 2.0f - 1.0f) * 3.14159265f;
    float absoluteX = x < 0.0f ? -x : x;
    float y = 1.27323954f * x - 0.405284735f * x * absoluteX;
    float absoluteY = y < 0.0f ? -y : y;

    return y + 0.225f * (y * absoluteY - y);
}

/* Alice uses 0x4996b438 (1234567.0f) as an entity-relative offset sentinel. */
static int is_static_texture_offset(const float offset[2])
{
    uint32_t first, second;

    memcpy(&first, &offset[0], sizeof(first));
    memcpy(&second, &offset[1], sizeof(second));
    return first != 0x4996b438U && second != 0x4996b438U;
}

void R_RmxInitShaderOptions(void)
{
    r_novertex_colors = ri.Cvar_Get("r_novertex_colors", "0", CVAR_ARCHIVE);
    r_turbulentTextures = ri.Cvar_Get("r_turbulentTextures", "1", CVAR_ARCHIVE);
    r_environmentMapping = ri.Cvar_Get("r_environmentMapping", "1", CVAR_ARCHIVE);
    r_gpu_uv_transform = ri.Cvar_Get("r_gpu_uv_transform", "1", CVAR_ARCHIVE);
    r_turbulentScale = ri.Cvar_Get("r_turbulentScale", "0.01", CVAR_ARCHIVE);
    r_turbulentShear = ri.Cvar_Get("r_turbulentShear", "0.0", CVAR_ARCHIVE);
}

/* Remix, r_vertexLight 2: drop only the lightmap stages and keep every other
 * stage, terrain blend passes included. In an opaque shader the first kept
 * stage stops blending and writes depth, and identity or diffuse colours
 * become vertex lighting. Returns the number of stages left; the rest are
 * cleared. */
int R_RmxVertexLightingRemoveLightmaps(shaderStage_t *stages, int maxStages, float shaderSort, int lightmapIndex)
{
    int i, numStages = 0;

    for (i = 0; i < maxStages; i++) {
        shaderStage_t *source = &stages[i];
        shaderStage_t *dest;

        if (!source->active)
            break;
        if (source->bundle[0].isLightmap || source->bundle[0].tcGen == 2)
            continue;

        dest = &stages[numStages];
        if (dest != source)
            memmove(dest, source, sizeof(*dest));

        if (shaderSort == 4.0f) {
            if (numStages == 0) {
                dest->stateBits = (dest->stateBits & ~0xffu) | 0x100;
                dest->alphaGen = 1;
            }
            if (dest->rgbGen == 1 || dest->rgbGen == 2 || dest->rgbGen == 10)
                dest->rgbGen = lightmapIndex == -1 ? 10 : 5;
        }
        numStages++;
    }
    for (i = numStages; i < maxStages; i++)
        memset(&stages[i], 0, sizeof(shaderStage_t));
    return numStages;
}

/* Keep animated waveform colours and FinishShader's fog-only passes. */
int RB_RmxShouldNeutralizeRGB(int rgbGen, int alphaGen)
{
    return rgbGen != CGEN_WAVEFORM && rgbGen != CGEN_MULTIPLY_BY_WAVEFORM &&
           rgbGen != CGEN_FOG && rgbGen != CGEN_ALPHA_FOG && alphaGen != AGEN_ALPHA_FOG;
}

int RB_RmxBeginTexCoords(void)
{
    int bundle;

    if (!qgl_texture_matrix_api_available())
        return 0;

    for (bundle = 0; bundle < NUM_TEXTURE_BUNDLES; ++bundle)
        matrix_identity(s_textureMatrices[bundle]);
    s_currentBundle = 0;
    s_gpuTexcoordsActive = 1;
    return 1;
}

void RB_RmxSetTexCoordBundle(int bundle)
{
    s_currentBundle = bundle;
}

void RB_RmxEndTexCoords(void)
{
    if (!s_gpuTexcoordsActive)
        return;
    s_gpuTexcoordsActive = 0;
    load_gl_texture_matrices();
}

void RB_RmxEndStageIteratorGeneric(void)
{
    if (s_textureMatricesApplied)
        clear_gl_texture_matrices();
}

int RB_RmxTurbulentTexCoords(const waveForm_t *wave)
{
    if (!s_gpuTexcoordsActive || !wave)
        return 0;

    {
        float now = wave->phase + backEnd.refdef.floatTime * wave->frequency;
        float scaleAmount = cvar_value(r_turbulentScale, 0.05f);
        float scaleX = 1.0f + texture_wobble(now) * scaleAmount;
        float scaleY = 1.0f + texture_wobble(now * 0.8f + 0.25f) * scaleAmount;
        float lateralWobble = texture_wobble(now) * wave->amplitude;
        float shear = texture_wobble(now * 0.7f + 0.15f) * cvar_value(r_turbulentShear, 0.0f);
        const float matrix[16] = {
            scaleX, 0.0f, 0.0f, 0.0f,
            shear, scaleY, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            0.5f * (1.0f - scaleX - shear) + lateralWobble, 0.5f * (1.0f - scaleY), 0.0f, 1.0f
        };

        /* scale around the centre; a later scroll modifier still supplies the fall */
        multiply_texture_matrix(s_currentBundle, matrix);
    }
    return 1;
}

int RB_RmxScaleTexCoords(const float scale[2])
{
    if (!s_gpuTexcoordsActive || !scale)
        return 0;

    {
        const float matrix[16] = {
            scale[0], 0.0f, 0.0f, 0.0f,
            0.0f, scale[1], 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 1.0f
        };
        multiply_texture_matrix(s_currentBundle, matrix);
    }
    return 1;
}

int RB_RmxScrollTexCoords(const float scrollSpeed[2])
{
    if (!s_gpuTexcoordsActive || !scrollSpeed || !is_static_texture_offset(scrollSpeed))
        return 0;

    /* TMOD_ENTITY_TRANSLATE passes currentEntity->e.shaderTexCoord; keep CPU path. */
    if (backEnd.currentEntity && scrollSpeed == backEnd.currentEntity->e.shaderTexCoord)
        return 0;

    {
        const float matrix[16] = {
            1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            texture_scroll_fraction(scrollSpeed[0] * backEnd.refdef.floatTime),
            texture_scroll_fraction(scrollSpeed[1] * backEnd.refdef.floatTime), 0.0f, 1.0f
        };
        multiply_texture_matrix(s_currentBundle, matrix);
    }
    return 1;
}

int RB_RmxOffsetTexCoords(const float offset[2])
{
    if (!s_gpuTexcoordsActive || !offset || !is_static_texture_offset(offset))
        return 0;

    {
        const float matrix[16] = {
            1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            offset[0], offset[1], 0.0f, 1.0f
        };
        multiply_texture_matrix(s_currentBundle, matrix);
    }
    return 1;
}

int RB_RmxTransformTexCoords(const texModInfo_t *tmi)
{
    float matrix[16];

    if (!s_gpuTexcoordsActive || !tmi)
        return 0;

    matrix_identity(matrix);
    matrix[0] = tmi->matrix[0][0];
    matrix[1] = tmi->matrix[0][1];
    matrix[4] = tmi->matrix[1][0];
    matrix[5] = tmi->matrix[1][1];
    matrix[12] = tmi->translate[0];
    matrix[13] = tmi->translate[1];
    multiply_texture_matrix(s_currentBundle, matrix);
    return 1;
}
