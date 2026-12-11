#include "MapaGLB.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "rlgl.h"

static void TrimWhitespace(char *str) {
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' ||
                       str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
}

bool LoadGlbConfigByKey(const char *config_txt_path, const char *assets_dir, const char *key_name, GlbMapConfig *out_cfg) {
    if (!config_txt_path || !key_name || !out_cfg) return false;
    memset(out_cfg, 0, sizeof(*out_cfg));
    out_cfg->position = (Vector3){ 0.0f, 0.0f, 0.0f };
    out_cfg->scale = 1.0f;

    FILE *f = fopen(config_txt_path, "r");
    if (!f) {
        TraceLog(LOG_ERROR, "No se pudo abrir %s", config_txt_path);
        return false;
    }

    char line[512];
    bool found = false;

    while (fgets(line, sizeof(line), f) != NULL) {
        char *p = line;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p == '\0' || *p == '#') continue;

        char key[64] = {0};
        char fname[128] = {0};
        float x = 0.0f, y = 0.0f, z = 0.0f, scale = 1.0f;

        int count = sscanf(p, "%63s %127s %f %f %f %f", key, fname, &x, &y, &z, &scale);
        if (count >= 2 && strcmp(key, key_name) == 0) {
            TrimWhitespace(fname);
            strncpy(out_cfg->filename, fname, sizeof(out_cfg->filename) - 1);
            if (count >= 5) out_cfg->position = (Vector3){ x, y, z };
            if (count >= 6 && scale > 0.0f) out_cfg->scale = scale;
            found = true;
            break;
        }
    }

    fclose(f);

    if (!found || out_cfg->filename[0] == '\0') {
        TraceLog(LOG_WARNING, "No se encontró '%s' en %s", key_name, config_txt_path);
        return false;
    }

    const char *dir = (assets_dir && assets_dir[0] != '\0') ? assets_dir : "assets";
    snprintf(out_cfg->filepath, sizeof(out_cfg->filepath), "%s/%s", dir, out_cfg->filename);
    return true;
}

bool LoadGlbMap(GlbMapScene *out, const char *glb_path, Vector3 default_pos, float default_scale) {
    if (!out || !glb_path) return false;
    memset(out, 0, sizeof(*out));
    out->position = default_pos;
    out->scale = default_scale;

    out->model = LoadModel(glb_path);
    if (out->model.meshCount == 0) {
        TraceLog(LOG_ERROR, "No se pudo cargar el GLB: %s", glb_path);
        return false;
    }

    // Garantiza normales validas (si el GLB no las trae se calculan aqui)
    RecalcularNormalesModelo(&out->model, false);

    out->loaded = true;
    return true;
}

void DrawGlbMap(const GlbMapScene *map, Color tint) {
    if (!map || !map->loaded || map->model.meshCount == 0) return;
    DrawModel(map->model, map->position, map->scale, tint);
}

void UnloadGlbMap(GlbMapScene *map) {
    if (!map) return;
    if (map->loaded && map->model.meshCount > 0) {
        UnloadModel(map->model);
    }
    memset(map, 0, sizeof(*map));
}

// ---------------------------------------------------------------------------
// Normales
// ---------------------------------------------------------------------------
static void CalcularNormalesMalla(Mesh *mesh) {
    int vc = mesh->vertexCount;
    if (!mesh->vertices || vc <= 0) return;

    if (!mesh->normals) {
        mesh->normals = (float *)MemAlloc((unsigned int)vc * 3 * sizeof(float));
        if (!mesh->normals) return;
    } else {
        memset(mesh->normals, 0, (size_t)vc * 3 * sizeof(float));
    }

    int tris = mesh->triangleCount;
    for (int t = 0; t < tris; t++) {
        int i0, i1, i2;
        if (mesh->indices) {
            i0 = mesh->indices[t * 3 + 0];
            i1 = mesh->indices[t * 3 + 1];
            i2 = mesh->indices[t * 3 + 2];
        } else {
            i0 = t * 3 + 0;
            i1 = t * 3 + 1;
            i2 = t * 3 + 2;
        }
        if (i0 >= vc || i1 >= vc || i2 >= vc) continue;

        const float *a = &mesh->vertices[i0 * 3];
        const float *b = &mesh->vertices[i1 * 3];
        const float *c = &mesh->vertices[i2 * 3];

        float e1x = b[0] - a[0], e1y = b[1] - a[1], e1z = b[2] - a[2];
        float e2x = c[0] - a[0], e2y = c[1] - a[1], e2z = c[2] - a[2];

        // Producto cruz SIN normalizar: pondera por area del triangulo (normales suaves)
        float nx = e1y * e2z - e1z * e2y;
        float ny = e1z * e2x - e1x * e2z;
        float nz = e1x * e2y - e1y * e2x;

        int idx[3] = { i0, i1, i2 };
        for (int k = 0; k < 3; k++) {
            mesh->normals[idx[k] * 3 + 0] += nx;
            mesh->normals[idx[k] * 3 + 1] += ny;
            mesh->normals[idx[k] * 3 + 2] += nz;
        }
    }

    for (int v = 0; v < vc; v++) {
        float *n = &mesh->normals[v * 3];
        float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len > 1e-8f) {
            n[0] /= len; n[1] /= len; n[2] /= len;
        } else {
            n[0] = 0.0f; n[1] = 1.0f; n[2] = 0.0f;
        }
    }
}

static void SubirNormalesGPU(Mesh *mesh) {
    if (mesh->vaoId == 0 || !mesh->vboId) return; // malla aun no subida a la GPU

    if (mesh->vboId[2] != 0) {
        // Ya existia el buffer de normales: solo se actualiza
        UpdateMeshBuffer(*mesh, 2, mesh->normals, mesh->vertexCount * 3 * (int)sizeof(float), 0);
    } else {
        // La malla se subio sin normales: se crea el buffer y se enlaza al atributo 2
        rlEnableVertexArray(mesh->vaoId);
        mesh->vboId[2] = rlLoadVertexBuffer(mesh->normals, mesh->vertexCount * 3 * (int)sizeof(float), false);
        rlSetVertexAttribute(2, 3, RL_FLOAT, false, 0, 0);
        rlEnableVertexAttribute(2);
        rlDisableVertexArray();
    }
}

void RecalcularNormalesModelo(Model *model, bool forzar) {
    if (!model) return;
    for (int i = 0; i < model->meshCount; i++) {
        Mesh *mesh = &model->meshes[i];
        bool faltan = (mesh->normals == NULL);
        if (!faltan && !forzar) continue;

        CalcularNormalesMalla(mesh);
        if (mesh->normals) SubirNormalesGPU(mesh);
        TraceLog(LOG_INFO, "Normales %s en malla %d (%d vertices)",
                 faltan ? "calculadas" : "recalculadas", i, mesh->vertexCount);
    }
}

void AsignarShaderModelo(Model *model, Shader shader) {
    if (!model) return;
    for (int i = 0; i < model->materialCount; i++) {
        model->materials[i].shader = shader;
    }
}
