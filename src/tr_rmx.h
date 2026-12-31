/* tr_rmx.h: RTX Remix renderer extensions (shader stages, vertex normals,
 * and QindieGL Remix front end). */
#ifndef TR_RMX_H
#define TR_RMX_H

#include "tr_local.h"

#ifdef __cplusplus
extern "C" {
#endif

/* tr_rmx.c */
void R_RmxOnGLInit(void);
void R_RmxRegister(void);
void R_RmxShutdown(void);
void R_RmxBeginFrame(void);
void R_RmxRenderScene(const refdef_t *fd);
void R_RmxAddLight(const float *origin, float intensity, uint32_t red, uint32_t green, uint32_t blue);
void R_RmxAddRefEntity(const refEntity_t *ent);
const refEntity_t *R_RmxSetFlameEntity(const refEntity_t *ent);
void R_RmxAddDrawSurf(const void *surface, const shader_t *shader);
void R_RmxDrawSprite(const refSprite_t *sprite);
void R_RmxBeginLoadWorldMap(const char *name);

/* tr_rmx_shade.c */
extern cvar_t *r_novertex_colors;
extern cvar_t *r_turbulentTextures;
extern cvar_t *r_environmentMapping;
extern cvar_t *r_gpu_uv_transform;
extern cvar_t *r_turbulentScale;
extern cvar_t *r_turbulentShear;

void R_RmxInitShaderOptions(void);
int R_RmxVertexLightingRemoveLightmaps(shaderStage_t *stages, int maxStages, float shaderSort, int lightmapIndex);
int RB_RmxShouldNeutralizeRGB(int rgbGen, int alphaGen);
int RB_RmxBeginTexCoords(void);
void RB_RmxSetTexCoordBundle(int bundle);
void RB_RmxEndTexCoords(void);
void RB_RmxEndStageIteratorGeneric(void);
int RB_RmxTurbulentTexCoords(const waveForm_t *wave);
int RB_RmxScaleTexCoords(const float scale[2]);
int RB_RmxScrollTexCoords(const float scrollSpeed[2]);
int RB_RmxOffsetTexCoords(const float offset[2]);
int RB_RmxTransformTexCoords(const texModInfo_t *tmi);

/* tr_rmx_normals.c */
void R_RmxInitNormalOptions(void);
void RB_RmxBeginSurface(const shader_t *shader);
void RB_RmxEndSurface(void);
void RB_RmxClearNormals(void);
void RB_RmxNormalsWritten(int firstVertex);
void RB_RmxStaticSurfaceNormals(int firstVertex, int debugType); /* face 1, triangles 2, grid 3 */
void RB_RmxSetNormalArray(void);

#ifdef __cplusplus
}
#endif

#endif
