#ifndef CONSTRUIR_MODELO_H
#define CONSTRUIR_MODELO_H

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

bool LoadAnimatedFaceModel(AnimatedFaceModel *out, const char *txt_path, const char *texture_path);
void ApplyShapeWeights(AnimatedFaceModel *m, const float *weights);
void DrawAnimatedFaceModel(const AnimatedFaceModel *m, Vector3 position, float scale, Color tint);
void UnloadAnimatedFaceModel(AnimatedFaceModel *m);

#endif // CONSTRUIR_MODELO_H
