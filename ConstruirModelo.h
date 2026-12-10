#ifndef ANIMATED_FACE_H
#define ANIMATED_FACE_H

#include <stdbool.h>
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

// Carga el .txt exportado desde Blender y la textura (opcional si texture_path es NULL o "")
bool LoadAnimatedFaceModel(AnimatedFaceModel *out, const char *txt_path, const char *texture_path);
// Aplica pesos (0.0f a 1.0f) para todos los Shape Keys posteriores a BASIS (tamaño: num_shapes - 1)
void ApplyShapeWeights(AnimatedFaceModel *m, const float *weights);
// Dibuja el modelo en la escena actual de Raylib (llamar dentro de BeginMode3D / EndMode3D)
void DrawAnimatedFaceModel(const AnimatedFaceModel *m, Vector3 position, float scale, Color tint);
// Libera toda la memoria de CPU y GPU asociada al modelo
void UnloadAnimatedFaceModel(AnimatedFaceModel *m);

#endif // ANIMATED_FACE_H
