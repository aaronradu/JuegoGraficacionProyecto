#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "raylib.h"

typedef struct {
    char name[64];
    float *positions; // num_vertices * 3
    float *uvs;       // num_vertices * 2
} ShapeKeyData;

typedef struct {
    int num_vertices;
    int num_triangles;
    int num_shapes;
    ShapeKeyData *shapes;
    unsigned short *indices; // num_triangles * 3
    Mesh mesh;
    Model model;
    Texture2D texture;
    bool has_texture;
} AnimatedFaceModel;

static void FreeAnimatedFaceModel(AnimatedFaceModel *m) {
    if (!m) return;

    if (m->has_texture) {
        UnloadTexture(m->texture);
    }

    // UnloadModel libera mesh y materiales asociados en Raylib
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
        FreeAnimatedFaceModel(out);
        return false;
    }

    for (int s = 0; s < out->num_shapes; s++) {
        char tag[32] = {0};
        if (fscanf(f, "%31s %63s", tag, out->shapes[s].name) != 2 || strcmp(tag, "SHAPE") != 0) {
            TraceLog(LOG_ERROR, "Se esperaba 'SHAPE <NOMBRE>' en bloque %d", s);
            fclose(f);
            FreeAnimatedFaceModel(out);
            return false;
        }

        out->shapes[s].positions = malloc((size_t)out->num_vertices * 3 * sizeof(float));
        out->shapes[s].uvs       = malloc((size_t)out->num_vertices * 2 * sizeof(float));

        if (!out->shapes[s].positions || !out->shapes[s].uvs) {
            TraceLog(LOG_ERROR, "Sin memoria para shape key '%s'", out->shapes[s].name);
            fclose(f);
            FreeAnimatedFaceModel(out);
            return false;
        }

        for (int v = 0; v < out->num_vertices; v++) {
            float x, y, z, u, v_coord;
            if (fscanf(f, "%f %f %f %f %f", &x, &y, &z, &u, &v_coord) != 5) {
                TraceLog(LOG_ERROR, "Error leyendo vértice %d en shape '%s'", v, out->shapes[s].name);
                fclose(f);
                FreeAnimatedFaceModel(out);
                return false;
            }
            out->shapes[s].positions[v * 3 + 0] = x;
            out->shapes[s].positions[v * 3 + 1] = y;
            out->shapes[s].positions[v * 3 + 2] = z;

            // En Blender UV.y = 0 suele ser abajo; en imágenes/OpenGL/Raylib a veces conviene invertir (1.0f - v_coord)
            // Si ves la textura invertida verticalmente, cambia uvs[v*2+1] a (1.0f - v_coord).
            out->shapes[s].uvs[v * 2 + 0] = u;
            out->shapes[s].uvs[v * 2 + 1] = v_coord;
        }
    }

    char tri_tag[32] = {0};
    if (fscanf(f, "%31s", tri_tag) != 1 || strcmp(tri_tag, "TRIANGLES") != 0) {
        TraceLog(LOG_ERROR, "Se esperaba 'TRIANGLES' al final del archivo");
        fclose(f);
        FreeAnimatedFaceModel(out);
        return false;
    }

    for (int t = 0; t < out->num_triangles; t++) {
        unsigned int a, b, c;
        if (fscanf(f, "%u %u %u", &a, &b, &c) != 3) {
            TraceLog(LOG_ERROR, "Error leyendo triángulo %d", t);
            fclose(f);
            FreeAnimatedFaceModel(out);
            return false;
        }
        out->indices[t * 3 + 0] = (unsigned short)a;
        out->indices[t * 3 + 1] = (unsigned short)b;
        out->indices[t * 3 + 2] = (unsigned short)c;
    }

    fclose(f);

    // Construir Mesh de Raylib usando BASIS (shape 0) como base
    Mesh mesh = { 0 };
    mesh.vertexCount   = out->num_vertices;
    mesh.triangleCount = out->num_triangles;

    mesh.vertices = malloc((size_t)out->num_vertices * 3 * sizeof(float));
    mesh.texcoords = malloc((size_t)out->num_vertices * 2 * sizeof(float));
    mesh.indices  = malloc((size_t)out->num_triangles * 3 * sizeof(unsigned short));

    memcpy(mesh.vertices, out->shapes[0].positions, (size_t)out->num_vertices * 3 * sizeof(float));
    memcpy(mesh.texcoords, out->shapes[0].uvs,       (size_t)out->num_vertices * 2 * sizeof(float));
    memcpy(mesh.indices, out->indices,               (size_t)out->num_triangles * 3 * sizeof(unsigned short));

    // Subir malla a GPU (dinámica = true para poder actualizar vértices con Shape Keys)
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

// Aplica pesos (de 0.0f a 1.0f) para todos los shape keys después de BASIS (índice 1..num_shapes-1)
void ApplyShapeWeights(AnimatedFaceModel *m, const float *weights) {
    if (!m || m->num_shapes <= 1) return;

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

    // Actualiza el VBO de posiciones en GPU sin recrear el modelo
    UpdateMeshBuffer(m->mesh, 0, m->mesh.vertices, m->num_vertices * 3 * sizeof(float), 0);
}

int main(void) {
    InitWindow(900, 600, "Rostro con Shape Keys y Textura - Raylib");
    SetTargetFPS(60);

    AnimatedFaceModel rostro = { 0 };
    if (!LoadAnimatedFaceModel(&rostro, "rostro.txt", "textura_rostro.png")) {
        CloseWindow();
        return 1;
    }

    Camera3D camera = {
        .position = (Vector3){ 0.0f, 1.5f, 6.0f },
        .target   = (Vector3){ 0.0f, 1.0f, 0.0f },
        .up       = (Vector3){ 0.0f, 1.0f, 0.0f },
        .fovy     = 45.0f,
        .projection = CAMERA_PERSPECTIVE
    };

    int extra_shapes = rostro.num_shapes > 1 ? rostro.num_shapes - 1 : 0;
    float *weights = calloc((size_t)(extra_shapes > 0 ? extra_shapes : 1), sizeof(float));

    while (!WindowShouldClose()) {
        // Ejemplo rápido: subir/bajar los primeros dos shape keys con teclas 1/2 y Q/W
        float dt = GetFrameTime();
        if (extra_shapes >= 1) {
            if (IsKeyDown(KEY_ONE)) weights[0] += dt * 1.5f;
            if (IsKeyDown(KEY_Q))   weights[0] -= dt * 1.5f;
            if (weights[0] < 0.0f) weights[0] = 0.0f;
            if (weights[0] > 1.0f) weights[0] = 1.0f;
        }
        if (extra_shapes >= 2) {
            if (IsKeyDown(KEY_TWO)) weights[1] += dt * 1.5f;
            if (IsKeyDown(KEY_W))   weights[1] -= dt * 1.5f;
            if (weights[1] < 0.0f) weights[1] = 0.0f;
            if (weights[1] > 1.0f) weights[1] = 1.0f;
        }

        ApplyShapeWeights(&rostro, weights);

        BeginDrawing();
            ClearBackground((Color){ 25, 25, 35, 255 });

            BeginMode3D(camera);
                DrawGrid(10, 1.0f);
                DrawModel(rostro.model, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
            EndMode3D();

            DrawText("Teclas 1/Q: Shape 1 | 2/W: Shape 2", 15, 15, 20, RAYWHITE);
        EndDrawing();
    }

    free(weights);
    FreeAnimatedFaceModel(&rostro);
    CloseWindow();
    return 0;
}
