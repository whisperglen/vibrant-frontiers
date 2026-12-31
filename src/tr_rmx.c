/* tr_rmx.c: RTX Remix front end for the renderer (QindieGL bridge).
 *
 * - dynamic lights, coronas (renderfx bit 3 entities and the km/bw flame
 *   shaders) and spark lights go to rmx_light_add;
 * - the 3D camera, map name and preferred camera-matrix address go to QindieGL;
 * - one UI marker draw before the first HUD scene of a frame;
 * - the rmx_flashlight_toggle command. */
#include <stdint.h>
#include <string.h>
#define RMX_ADD_IMPL
#include "qindie_rmx.h"
#include "tr_rmx.h"

static cvar_t *r_rmx_coronas;
static cvar_t *r_rmx_dynamiclight;
static uint32_t r_rmxdlights;
static uint32_t r_rmxcoronas;

static const float RMX_SPARK_LIGHT_INTENSITY = 48.0f;

/* ---- flashlight command ---------------------------------------------------- */

static const char s_flashlightToggleCommand[] = "rmx_flashlight_toggle";
static int s_flashlightCommandRegistered;

static void __cdecl R_RmxFlashlightToggle_f(void)
{
    const cvar_t *game = ri.Cvar_Get("com_game", "", CVAR_INIT);

    rmx_flashlight_enable(-1);
    /* play a switch sound */
    if (game && Q_stricmp(game->string, "fakk") == 0) {
        /* TODO: pick a FAKK2 switch/click sound (see vibrant/resources/notes.md) */
    } else {
        ri.Cmd_ExecuteText(EXEC_APPEND, "play sound/ambience/special/padlock1.wav");
    }
}

/* ---- UI marker ---------------------------------------------------------------
 * Remix switches permanently to its UI path after its first orthographic,
 * no-depth-write draw of a frame. Emit one marker just before the first
 * HUD RE_RenderScene, while that 2D state is still active. */

static GLuint s_uiMarkerTexture;
static int s_uiMarkerEmittedThisFrame;

static int ui_marker_qgl_ready(void)
{
    return qglGetIntegerv && qglIsEnabled && qglBindTexture && qglGenTextures && qglTexParameteri &&
           qglTexImage2D && qglEnable && qglDisable && qglBegin && qglEnd && qglTexCoord2f && qglVertex2f;
}

static int create_ui_marker_texture(void)
{
    static const unsigned char markerPixels[2 * 2 * 4] = {
        0xff, 0x00, 0xff, 0xff,
        0x00, 0xff, 0xff, 0xff,
        0x00, 0xff, 0xff, 0xff,
        0xff, 0x00, 0xff, 0xff
    };
    GLint savedActiveTexture, savedTexture2D;
    GLuint markerTexture = 0;

    if (s_uiMarkerTexture)
        return 1;
    if (!ui_marker_qgl_ready())
        return 0;

    savedActiveTexture = GL_TEXTURE0_ARB;
    if (qglActiveTextureARB) {
        qglGetIntegerv(GL_ACTIVE_TEXTURE_ARB, &savedActiveTexture);
        qglActiveTextureARB(GL_TEXTURE0_ARB);
    }
    qglGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTexture2D);

    qglGenTextures(1, &markerTexture);
    if (markerTexture) {
        qglBindTexture(GL_TEXTURE_2D, markerTexture);
        qglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        qglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        qglTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, markerPixels);
        s_uiMarkerTexture = markerTexture;
    }

    qglBindTexture(GL_TEXTURE_2D, (GLuint)savedTexture2D);
    if (qglActiveTextureARB)
        qglActiveTextureARB((GLenum)savedActiveTexture);

    if (!s_uiMarkerTexture)
        return 0;

    ri.Printf(PRINT_DEVELOPER, "Remix UI marker texture created: %u\n", (unsigned int)s_uiMarkerTexture);
    return 1;
}

static int emit_ui_marker_draw(void)
{
    GLint savedActiveTexture, savedTexture2D;
    GLboolean texture2DWasEnabled;

    if (!create_ui_marker_texture())
        return 0;

    savedActiveTexture = GL_TEXTURE0_ARB;
    if (qglActiveTextureARB) {
        qglGetIntegerv(GL_ACTIVE_TEXTURE_ARB, &savedActiveTexture);
        qglActiveTextureARB(GL_TEXTURE0_ARB);
    }
    qglGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTexture2D);
    texture2DWasEnabled = qglIsEnabled(GL_TEXTURE_2D);

    qglEnable(GL_TEXTURE_2D);
    qglBindTexture(GL_TEXTURE_2D, s_uiMarkerTexture);
    qglBegin(GL_QUADS);
    qglTexCoord2f(0.0f, 0.0f); qglVertex2f(0.0f, 0.0f);
    qglTexCoord2f(1.0f, 0.0f); qglVertex2f(64.0f, 0.0f);
    qglTexCoord2f(1.0f, 1.0f); qglVertex2f(64.0f, 64.0f);
    qglTexCoord2f(0.0f, 1.0f); qglVertex2f(0.0f, 64.0f);
    qglEnd();

    qglBindTexture(GL_TEXTURE_2D, (GLuint)savedTexture2D);
    if (!texture2DWasEnabled)
        qglDisable(GL_TEXTURE_2D);
    if (qglActiveTextureARB)
        qglActiveTextureARB((GLenum)savedActiveTexture);
    return 1;
}

static void destroy_ui_marker_texture(void)
{
    GLint savedActiveTexture, savedTexture2D;
    GLuint markerTexture = s_uiMarkerTexture;

    s_uiMarkerTexture = 0;
    s_uiMarkerEmittedThisFrame = 0;
    if (!markerTexture || !qglGetIntegerv || !qglBindTexture || !qglDeleteTextures)
        return;

    savedActiveTexture = GL_TEXTURE0_ARB;
    if (qglActiveTextureARB) {
        qglGetIntegerv(GL_ACTIVE_TEXTURE_ARB, &savedActiveTexture);
        qglActiveTextureARB(GL_TEXTURE0_ARB);
    }
    qglGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTexture2D);
    qglDeleteTextures(1, &markerTexture);
    if ((GLuint)savedTexture2D != markerTexture)
        qglBindTexture(GL_TEXTURE_2D, (GLuint)savedTexture2D);
    if (qglActiveTextureARB)
        qglActiveTextureARB((GLenum)savedActiveTexture);
}

/* ---- spark lights: sprite records can be drawn in several views a frame -- */

typedef struct spark_light_record_s {
    const void *sprite;
    float origin[3];
} spark_light_record_t;
enum { MAX_SPARK_LIGHT_RECORDS = 4096 };
static spark_light_record_t s_sparkLightRecords[MAX_SPARK_LIGHT_RECORDS];
static uint32_t s_sparkLightRecordCount;
static int s_sparkLightOverflowLogged;

/* ---- flame coronas: the entity whose surfaces are being added ------------- */

static const refEntity_t *s_flameSurfaceEntity;

/* ---- entry points --------------------------------------------------------- */

void R_RmxOnGLInit(void)
{
    /* Remix reads the camera from backEnd.view.worldModelMatrix */
    qind_mat_preferred_address(backEnd.view.worldModelMatrix);
}

void R_RmxRegister(void)
{
    r_rmx_coronas = ri.Cvar_Get("rmx_coronas", "1", CVAR_ARCHIVE);
    r_rmx_dynamiclight = ri.Cvar_Get("rmx_dynamiclight", "1", CVAR_ARCHIVE);

    if (!s_flashlightCommandRegistered) {
        ri.Cmd_AddCommand(s_flashlightToggleCommand, R_RmxFlashlightToggle_f);
        s_flashlightCommandRegistered = 1;
    }

    R_RmxOnGLInit();
}

void R_RmxBeginLoadWorldMap(const char *name)
{
    rmx_begin_loading_map(name);
}

void R_RmxShutdown(void)
{
    destroy_ui_marker_texture();

    if (s_flashlightCommandRegistered) {
        ri.Cmd_RemoveCommand(s_flashlightToggleCommand);
        s_flashlightCommandRegistered = 0;
    }
}

void R_RmxBeginFrame(void)
{
    s_sparkLightRecordCount = 0;
    s_sparkLightOverflowLogged = 0;
    r_rmxdlights = 0;
    r_rmxcoronas = 0;
    s_uiMarkerEmittedThisFrame = 0;

    if (r_rmx_dynamiclight && r_rmx_dynamiclight->modified) {
        r_rmx_dynamiclight->modified = 0;
        rmx_lights_clear(LIGHT_DYNAMIC);
    }
    if (r_rmx_coronas && r_rmx_coronas->modified) {
        r_rmx_coronas->modified = 0;
        rmx_lights_clear(LIGHT_CORONA);
    }
}

/* Feed Remix the active 3D camera before the renderer consumes the view. */
void R_RmxRenderScene(const refdef_t *fd)
{
    static const float identity[9] = { 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f };

    if (!fd)
        return;

    if (memcmp(identity, fd->viewaxis, sizeof(identity)) != 0)
        rmx_setplayerpos(fd->vieworg, fd->viewaxis[0]);

    /* HUD refdefs use a backend clear flag, which matches rdflags != 0 */
    if (!s_uiMarkerEmittedThisFrame && fd->rdflags != 0 && emit_ui_marker_draw())
        s_uiMarkerEmittedThisFrame = 1;
}

/* The colours arrive as float bit patterns (see RE_AddLightToScene). */
void R_RmxAddLight(const float *origin, float intensity, uint32_t red, uint32_t green, uint32_t blue)
{
    float color[3];

    if (!r_rmx_dynamiclight || !r_rmx_dynamiclight->value)
        return;

    memcpy(&color[0], &red, 4);
    memcpy(&color[1], &green, 4);
    memcpy(&color[2], &blue, 4);
    rmx_light_add(LIGHT_DYNAMIC, (int)r_rmxdlights, origin, origin, color, intensity);
    ++r_rmxdlights;
}

/* R_DrawLensFlares identifies static torch and lamp candidates by renderfx
 * bit 3. */
void R_RmxAddRefEntity(const refEntity_t *ent)
{
    float color[3];

    if (!ent || !r_rmx_coronas || !r_rmx_coronas->value || !(ent->renderfx & 0x8))
        return;

    color[0] = ent->shaderRGBA[0] / 255.0f;
    color[1] = ent->shaderRGBA[1] / 255.0f;
    color[2] = ent->shaderRGBA[2] / 255.0f;
    rmx_light_add(LIGHT_CORONA, (int)r_rmxcoronas, ent->origin, ent->origin, color, 0.0f);
    ++r_rmxcoronas;
}

const refEntity_t *R_RmxSetFlameEntity(const refEntity_t *ent)
{
    const refEntity_t *previous = s_flameSurfaceEntity;
    s_flameSurfaceEntity = ent;
    return previous;
}

void R_RmxAddDrawSurf(const void *surface, const shader_t *shader)
{
    int colorType;
    float color[3];
    float faceCenter[3] = { 0.0f, 0.0f, 0.0f };
    const float *origin;

    if (!shader || !r_rmx_coronas || !r_rmx_coronas->value)
        return;

    colorType = Q_stricmp(shader->name, "textures/special/km_flame") == 0 ? 1
              : (Q_stricmp(shader->name, "textures/special/bw_flame") == 0 ? 2 : 0);
    if (!colorType)
        return;

    color[0] = 1.0f;
    color[1] = colorType == 1 ? 0.49f : 1.0f;
    color[2] = colorType == 1 ? 0.12f : 1.0f;

    if (s_flameSurfaceEntity) {
        origin = s_flameSurfaceEntity->origin;
    } else {
        const srfSurfaceFace_t *face = (const srfSurfaceFace_t *)surface;
        int i, axis;
        double sum[3] = { 0.0, 0.0, 0.0 };

        if (!face || face->surfaceType != SF_FACE)
            return;
        if (face->numPoints < 3 || face->numPoints > 64)
            return;
        for (i = 0; i < face->numPoints; ++i) {
            for (axis = 0; axis < 3; ++axis)
                sum[axis] += face->points[i][axis];
        }
        for (axis = 0; axis < 3; ++axis)
            faceCenter[axis] = (float)(sum[axis] / face->numPoints);
        origin = faceCenter;
    }
    rmx_light_add(LIGHT_CORONA, (int)r_rmxcoronas, origin, origin, color, 0.0f);
    ++r_rmxcoronas;
}

void R_RmxDrawSprite(const refSprite_t *sprite)
{
    const char *shaderName = tess.shader ? tess.shader->name : NULL;
    uint32_t i;
    int alreadyEmitted = 0;

    if (!sprite || !r_rmx_dynamiclight || !r_rmx_dynamiclight->value || !shaderName ||
        Q_stricmp(shaderName, "sparkparticle") != 0)
        return;

    for (i = 0; i < s_sparkLightRecordCount; ++i) {
        if (s_sparkLightRecords[i].sprite == sprite &&
            memcmp(s_sparkLightRecords[i].origin, sprite->origin, sizeof(s_sparkLightRecords[i].origin)) == 0) {
            alreadyEmitted = 1;
            break;
        }
    }

    if (!alreadyEmitted && s_sparkLightRecordCount < MAX_SPARK_LIGHT_RECORDS) {
        spark_light_record_t *record = &s_sparkLightRecords[s_sparkLightRecordCount++];
        float color[3] = { 1.0f, 0.75f, 0.20f };
        record->sprite = sprite;
        memcpy(record->origin, sprite->origin, sizeof(record->origin));
        rmx_light_add(LIGHT_DYNAMIC, (int)r_rmxdlights, sprite->origin, sprite->origin, color, RMX_SPARK_LIGHT_INTENSITY);
        ++r_rmxdlights;
    } else if (!alreadyEmitted && !s_sparkLightOverflowLogged) {
        ri.Printf(PRINT_WARNING, "WARN: spark light per-frame record limit reached\n");
        s_sparkLightOverflowLogged = 1;
    }
}
