#include "ConstruirModelo.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void RecalculateMeshNormals(Mesh *mesh) {
    if (!mesh || !mesh->vertices || !mesh->indices || mesh->vertexCount <= 0 || mesh->triangleCount <= 0) {
        return;
    }

    if (!mesh->normals) {
        mesh->normals = calloc((size_t)mesh->vertexCount * 3, sizeof(float));
        if (!mesh->normals) return;
    } else {
        memset(mesh->normals, 0, (size_t)mesh->vertexCount * 3 * sizeof(float));
    }

    for (int t = 0; t < mesh->triangleCount; t++) {
        unsigned short i0 = mesh->indices[t * 3 + 0];
        unsigned short i1 = mesh->indices[t * 3 + 1];
        unsigned short i2 = mesh->indices[t * 3 + 2];

        float *v0 = &mesh->vertices[i0 * 3];
        float *v1 = &mesh->vertices[i1 * 3];
        float *v2 = &mesh->vertices[i2 * 3];

        float e1x = v1[0] - v0[0], e1y = v1[1] - v0[1], e1z = v1[2] - v0[2];
        float e2x = v2[0] - v0[0], e2y = v2[1] - v0[1], e2z = v2[2] - v0[2];

        float nx = e1y * e2z - e1z * e2y;
        float ny = e1z * e2x - e1x * e2z;
        float nz = e1x * e2y - e1y * e2x;

        unsigned short idx[3] = { i0, i1, i2 };
        for (int k = 0; k < 3; k++) {
            unsigned short vi = idx[k];
            mesh->normals[vi * 3 + 0] += nx;
            mesh->normals[vi * 3 + 1] += ny;
            mesh->normals[vi * 3 + 2] += nz;
        }
    }

    for (int v = 0; v < mesh->vertexCount; v++) {
        float *n = &mesh->normals[v * 3];
        float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len > 1e-6f) {
            n[0] /= len;
            n[1] /= len;
            n[2] /= len;
        } else {
            n[0] = 0.0f;
            n[1] = 1.0f;
            n[2] = 0.0f;
        }
    }
}

void UnloadAnimatedFaceModel(AnimatedFaceModel *m) {
    if (!m) return;

    if (m->has_texture) {
        UnloadTexture(m->texture);
    }

    if (m->model.meshCount > 0) {
        UnloadModel(m->model);
    }

    if (m->shapes) {
        for (int s = 0; s < m->num_shapes; s++) {
            free(m->shapes[s].positions);
            free(m->shapes[s].uvs);
        }
        free(m->shapes);
    }

    free(m->indices);
    memset(m, 0, sizeof(*m));
}

bool LoadAnimatedFaceModel(AnimatedFaceModel *out, const char *txt_path, const char *texture_path) {
    if (!out || !txt_path) return false;
    memset(out, 0, sizeof(*out));

    FILE *f = fopen(txt_path, "r");
    if (!f) {
        TraceLog(LOG_ERROR, "No se pudo abrir el archivo de malla: %s", txt_path);
        return false;
    }

    if (fscanf(f, "%d %d %d", &out->num_vertices, &out->num_triangles, &out->num_shapes) != 3 ||
        out->num_vertices <= 0 || out->num_triangles <= 0 || out->num_shapes <= 0) {
        TraceLog(LOG_ERROR, "Cabecera inválida en %s", txt_path);
        fclose(f);
        return false;
    }

    out->shapes = calloc((size_t)out->num_shapes, sizeof(ShapeKeyData));
    out->indices = malloc((size_t)out->num_triangles * 3 * sizeof(unsigned short));

    if (!out->shapes || !out->indices) {
        TraceLog(LOG_ERROR, "Sin memoria para estructuras del modelo");
        fclose(f);
        UnloadAnimatedFaceModel(out);
        return false;
    }

    for (int s = 0; s < out->num_shapes; s++) {
        char tag[32] = {0};
        if (fscanf(f, "%31s %63s", tag, out->shapes[s].name) != 2 || strcmp(tag, "SHAPE") != 0) {
            TraceLog(LOG_ERROR, "Se esperaba 'SHAPE <NOMBRE>' en bloque %d", s);
            fclose(f);
            UnloadAnimatedFaceModel(out);
            return false;
        }

        out->shapes[s].positions = malloc((size_t)out->num_vertices * 3 * sizeof(float));
        out->shapes[s].uvs       = malloc((size_t)out->num_vertices * 2 * sizeof(float));

        if (!out->shapes[s].positions || !out->shapes[s].uvs) {
            TraceLog(LOG_ERROR, "Sin memoria para shape key '%s'", out->shapes[s].name);
            fclose(f);
            UnloadAnimatedFaceModel(out);
            return false;
        }

        for (int v = 0; v < out->num_vertices; v++) {
            float x, y, z, u, v_coord;
            if (fscanf(f, "%f %f %f %f %f", &x, &y, &z, &u, &v_coord) != 5) {
                TraceLog(LOG_ERROR, "Error leyendo vértice %d en shape '%s'", v, out->shapes[s].name);
                fclose(f);
                UnloadAnimatedFaceModel(out);
                return false;
            }
            out->shapes[s].positions[v * 3 + 0] = x;
            out->shapes[s].positions[v * 3 + 1] = y;
            out->shapes[s].positions[v * 3 + 2] = z;

            // Corregido para evitar que quede espejada en Y respecto a Blender
            out->shapes[s].uvs[v * 2 + 0] = u;
            out->shapes[s].uvs[v * 2 + 1] = 1.0f - v_coord;
        }
    }

    char tri_tag[32] = {0};
    if (fscanf(f, "%31s", tri_tag) != 1 || strcmp(tri_tag, "TRIANGLES") != 0) {
        TraceLog(LOG_ERROR, "Se esperaba 'TRIANGLES' al final del archivo");
        fclose(f);
        UnloadAnimatedFaceModel(out);
        return false;
    }

    for (int t = 0; t < out->num_triangles; t++) {
        unsigned int a, b, c;
        if (fscanf(f, "%u %u %u", &a, &b, &c) != 3) {
            TraceLog(LOG_ERROR, "Error leyendo triángulo %d", t);
            fclose(f);
            UnloadAnimatedFaceModel(out);
            return false;
        }
        out->indices[t * 3 + 0] = (unsigned short)a;
        out->indices[t * 3 + 1] = (unsigned short)b;
        out->indices[t * 3 + 2] = (unsigned short)c;
    }

    fclose(f);

    Mesh mesh = { 0 };
    mesh.vertexCount   = out->num_vertices;
    mesh.triangleCount = out->num_triangles;

    mesh.vertices  = malloc((size_t)out->num_vertices * 3 * sizeof(float));
    mesh.texcoords = malloc((size_t)out->num_vertices * 2 * sizeof(float));
    mesh.indices   = malloc((size_t)out->num_triangles * 3 * sizeof(unsigned short));

    memcpy(mesh.vertices,  out->shapes[0].positions, (size_t)out->num_vertices * 3 * sizeof(float));
    memcpy(mesh.texcoords, out->shapes[0].uvs,       (size_t)out->num_vertices * 2 * sizeof(float));
    memcpy(mesh.indices,   out->indices,               (size_t)out->num_triangles * 3 * sizeof(unsigned short));

    RecalculateMeshNormals(&mesh);

    UploadMesh(&mesh, true);
    out->mesh = mesh;
    out->model = LoadModelFromMesh(out->mesh);

    if (texture_path && texture_path[0] != '\0') {
        out->texture = LoadTexture(texture_path);
        if (out->texture.id != 0) {
            out->has_texture = true;
            SetMaterialTexture(&out->model.materials[0], MATERIAL_MAP_ALBEDO, out->texture);
        } else {
            TraceLog(LOG_WARNING, "No se pudo cargar la textura: %s", texture_path);
        }
    }

    return true;
}

void ApplyShapeWeights(AnimatedFaceModel *m, const float *weights) {
    if (!m || !weights || m->num_shapes <= 1) return;

    const float *base = m->shapes[0].positions;
    float *dst = m->mesh.vertices;

    for (int v = 0; v < m->num_vertices; v++) {
        float px = base[v * 3 + 0];
        float py = base[v * 3 + 1];
        float pz = base[v * 3 + 2];

        for (int s = 1; s < m->num_shapes; s++) {
            float w = weights[s - 1];
            if (w != 0.0f) {
                const float *sk = m->shapes[s].positions;
                px += w * (sk[v * 3 + 0] - base[v * 3 + 0]);
                py += w * (sk[v * 3 + 1] - base[v * 3 + 1]);
                pz += w * (sk[v * 3 + 2] - base[v * 3 + 2]);
            }
        }

        dst[v * 3 + 0] = px;
        dst[v * 3 + 1] = py;
        dst[v * 3 + 2] = pz;
    }

    RecalculateMeshNormals(&m->mesh);

    UpdateMeshBuffer(m->mesh, 0, m->mesh.vertices, m->num_vertices * 3 * sizeof(float), 0);
    UpdateMeshBuffer(m->mesh, 2, m->mesh.normals,  m->num_vertices * 3 * sizeof(float), 0);
}

void DrawAnimatedFaceModel(const AnimatedFaceModel *m, Vector3 position, float scale, Color tint) {
    if (!m || m->model.meshCount == 0) return;
    DrawModel(m->model, position, scale, tint);
}
