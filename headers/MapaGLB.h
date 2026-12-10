#ifndef MAPA_GLB_H
#define MAPA_GLB_H

#include <stdbool.h>
#include "raylib.h"

typedef struct {
    char filename[128];
    char filepath[256];
    Vector3 position;
    float scale;
} GlbMapConfig;

typedef struct {
    Model model;
    bool loaded;
    Vector3 position;
    float scale;
} GlbMapScene;

bool LoadGlbConfigByKey(const char *config_txt_path, const char *assets_dir, const char *key_name, GlbMapConfig *out_cfg);
bool LoadGlbMap(GlbMapScene *out, const char *glb_path, Vector3 default_pos, float default_scale);
void DrawGlbMap(const GlbMapScene *map, Color tint);
void UnloadGlbMap(GlbMapScene *map);

#endif // MAPA_GLB_H
