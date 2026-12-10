#include "MapaGLB.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
