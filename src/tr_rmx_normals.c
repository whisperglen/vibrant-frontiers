/* tr_rmx_normals.c: vertex normals and per-batch normal smoothing for RTX Remix.
 *
 * Remix receives normals through glNormalPointer only for batches where every
 * vertex has a real normal. rb_rmxNormalVertexes tracks the batch's leading
 * vertices that do:
 * - RB_BeginSurface and any code that empties tess reset it to 0;
 * - a tessellator that writes normals calls RB_RmxNormalsWritten with its
 *   first vertex; one surface without normals in a batch disables the array
 *   for that batch;
 * - the stage iterators call RB_RmxSetNormalArray next to qglVertexPointer. */
#include <stdint.h>
#include <string.h>
#include "tr_rmx.h"
#include "normal_smoothing.h"

static cvar_t *rmx_normals_debug;
static cvar_t *rmx_normals_smooth;
static cvar_t *rmx_normals_smooth_mode;

static int rb_rmxNormalVertexes;

void R_RmxInitNormalOptions(void)
{
    rmx_normals_debug = ri.Cvar_Get("rmx_normals_debug", "0", 0);
    rmx_normals_smooth = ri.Cvar_Get("rmx_normals_smooth", "1", 0);
    rmx_normals_smooth_mode = ri.Cvar_Get("rmx_normals_smooth_mode", "1", 0);
}

static int smoothing_enabled(void)
{
    return rmx_normals_smooth && rmx_normals_smooth->integer;
}

void RB_RmxBeginSurface(const shader_t *shader)
{
    (void)shader;
    rb_rmxNormalVertexes = 0;
    if (smoothing_enabled())
        NormalSmoothing_Reset();
}

void RB_RmxEndSurface(void)
{
    if (smoothing_enabled() && (!rmx_normals_debug || !rmx_normals_debug->integer))
        NormalSmoothing_Run(tess.positions[0], tess.normals[0], (const uint32_t *)tess.indices,
                            tess.numVertices, tess.numIndices,
                            rmx_normals_smooth_mode ? rmx_normals_smooth_mode->integer : 0);
}

void RB_RmxClearNormals(void)
{
    rb_rmxNormalVertexes = 0;
}

void RB_RmxNormalsWritten(int firstVertex)
{
    if (rb_rmxNormalVertexes >= firstVertex)
        rb_rmxNormalVertexes = tess.numVertices;
}

void RB_RmxStaticSurfaceNormals(int firstVertex, int debugType)
{
    int i;

    RB_RmxNormalsWritten(firstVertex);

    if ((debugType == 1 || debugType == 2) && smoothing_enabled())
        NormalSmoothing_Mark(firstVertex, tess.numVertices);

    if (rmx_normals_debug && rmx_normals_debug->integer == debugType) {
        for (i = firstVertex; i < tess.numVertices; i++) {
            tess.normals[i][0] = 1.0f;
            tess.normals[i][1] = 0.0f;
            tess.normals[i][2] = 0.0f;
        }
    }
}

void RB_RmxSetNormalArray(void)
{
    if (tess.numVertices > 0 && rb_rmxNormalVertexes >= tess.numVertices) {
        qglNormalPointer(GL_FLOAT, 16, tess.normals);
        qglEnableClientState(GL_NORMAL_ARRAY);
    } else {
        qglDisableClientState(GL_NORMAL_ARRAY);
    }
}
