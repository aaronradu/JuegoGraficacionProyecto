#include "ConfigJuego.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "raymath.h"

void EstablecerExpresion(AnimatedFaceModel *modelo, bool modelo_ok, int extra_shapes, float pesos[16], int indice_shape, float peso) {
    for (int i = 0; i < 16; i++) pesos[i] = 0.0f;
    if (modelo_ok && modelo && extra_shapes > 0 && indice_shape >= 0 && indice_shape < extra_shapes && indice_shape < 16) {
        pesos[indice_shape] = Clamp(peso, 0.0f, 1.0f);
    }
    if (modelo_ok && modelo && extra_shapes > 0) {
        ApplyShapeWeights(modelo, pesos);
    }
}

ConfigRondaGaviota ObtenerConfigRondaGaviota(int ronda) {
    if (ronda <= 1) {
        return (ConfigRondaGaviota){
            .numero = 1,
            .vel_gallina = 3.0f,
            .cadencia_disparo = 0.95f,
            .duracion_segundos = 15.0f
        };
    } else if (ronda == 2) {
        return (ConfigRondaGaviota){
            .numero = 2,
            .vel_gallina = 4.6f,
            .cadencia_disparo = 0.80f,
            .duracion_segundos = 15.0f
        };
    } else {
        return (ConfigRondaGaviota){
            .numero = 3,
            .vel_gallina = 6.4f,
            .cadencia_disparo = 0.45f,
            .duracion_segundos = 15.0f
        };
    }
}

ConfigRondaPollo ObtenerConfigRondaPollo(int ronda) {
    if (ronda <= 1) {
        return (ConfigRondaPollo){
            .numero = 1,
            .mult_velocidad_manos = 0.65f,
            .cadencia_disparo = 0.55f,
            .vida_jefe = 80.0f,
            .duracion_segundos = 60.0f
        };
    } else if (ronda == 2) {
        return (ConfigRondaPollo){
            .numero = 2,
            .mult_velocidad_manos = 1.0f,
            .cadencia_disparo = 0.55f,
            .vida_jefe = 100.0f,
            .duracion_segundos = 60.0f
        };
    } else {
        return (ConfigRondaPollo){
            .numero = 3,
            .mult_velocidad_manos = 1.25f,
            .cadencia_disparo = 0.25f,
            .vida_jefe = 120.0f,
            .duracion_segundos = 60.0f
        };
    }
}

int ObtenerProbabilidadEsquiveGallina(float tiempo_restante, float duracion_total) {
    float tiempo_transcurrido = duracion_total - tiempo_restante;
    if (tiempo_transcurrido <= 5.0f) {
        return 95;
    } else if (tiempo_restante <= 5.0f) {
        return 50;
    } else {
        return 80;
    }
}

void CamaraPorDefecto(Vector3 *out_pos, Vector3 *out_target, float *out_fov) {
    *out_pos = (Vector3){ 0.0f, 4.0f, 10.0f };
    *out_target = (Vector3){ 0.0f, 1.0f, 0.0f };
    *out_fov = 45.0f;
}

// ---------------------------------------------------------------------------
// Lectura / escritura generica del archivo unico de configuracion
// ---------------------------------------------------------------------------
static bool EsEspacio(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// Devuelve en out_args todo lo que sigue a la clave (sin espacios al inicio/final).
bool ConfigBuscarLinea(const char *path, const char *clave, char *out_args, size_t out_size) {
    if (!path || !clave || !out_args || out_size == 0) return false;
    FILE *f = fopen(path, "r");
    if (!f) return false;

    size_t kl = strlen(clave);
    char line[512];
    bool found = false;

    while (fgets(line, sizeof(line), f) != NULL) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '#' || *p == '\r' || *p == '\n') continue;

        if (strncmp(p, clave, kl) == 0 && EsEspacio(p[kl])) {
            p += kl;
            while (*p == ' ' || *p == '\t') p++;
            size_t n = strlen(p);
            while (n > 0 && EsEspacio(p[n - 1])) p[--n] = '\0';
            snprintf(out_args, out_size, "%s", p);
            found = true;
            break;
        }
    }

    fclose(f);
    return found;
}

// Reemplaza la linea de la clave (o la agrega al final). El resto del archivo queda intacto.
bool ConfigGuardarLinea(const char *path, const char *clave, const char *args) {
    if (!path || !clave || !args) return false;

    char *buf = NULL;
    long n = 0;
    FILE *f = fopen(path, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (n < 0) n = 0;
        buf = (char *)malloc((size_t)n + 1);
        if (!buf) { fclose(f); return false; }
        n = (long)fread(buf, 1, (size_t)n, f);
        buf[n] = '\0';
        fclose(f);
    }

    FILE *o = fopen(path, "wb");
    if (!o) {
        TraceLog(LOG_ERROR, "No se pudo escribir %s", path);
        free(buf);
        return false;
    }

    if (!buf) {
        fprintf(o, "# Configuracion del juego. Formato: CLAVE valores...\n");
        fprintf(o, "# MAPA / PERSONAJE : ARCHIVO.glb X Y Z ESCALA\n");
        fprintf(o, "# CAMARA           : POS_X POS_Y POS_Z TARGET_X TARGET_Y TARGET_Z FOV\n");
        fprintf(o, "# MODELO_INICIAL / MODELO_FINAL : X Y Z ESCALA ROT_X ROT_Y\n");
        fprintf(o, "# AREA             : MIN_X MAX_X MIN_Z MAX_Z\n\n");
    }

    size_t kl = strlen(clave);
    bool reemplazada = false;

    if (buf) {
        char *p = buf;
        while (*p) {
            char *eol = strchr(p, '\n');
            size_t len = eol ? (size_t)(eol - p) : strlen(p);

            const char *q = p;
            while (q < p + len && (*q == ' ' || *q == '\t')) q++;
            size_t resto = (size_t)(p + len - q);
            bool es_clave = resto >= kl && strncmp(q, clave, kl) == 0 &&
                            (resto == kl || EsEspacio(q[kl]));

            if (es_clave && !reemplazada) {
                fprintf(o, "%-15s %s\n", clave, args);
                reemplazada = true;
            } else {
                fwrite(p, 1, len, o);
                if (eol) fputc('\n', o);
            }
            p += len + (eol ? 1 : 0);
        }
        if (!reemplazada && n > 0 && buf[n - 1] != '\n') fputc('\n', o);
    }

    if (!reemplazada) fprintf(o, "%-15s %s\n", clave, args);

    fclose(o);
    free(buf);
    return true;
}

// ---------------------------------------------------------------------------
// Camara
// ---------------------------------------------------------------------------
bool CargarCamaraGuardada(const char *path, Vector3 *out_pos, Vector3 *out_target, float *out_fov) {
    char args[256];
    if (!ConfigBuscarLinea(path, CFG_CLAVE_CAMARA, args, sizeof(args))) return false;

    float px, py, pz, tx, ty, tz, fov;
    if (sscanf(args, "%f %f %f %f %f %f %f", &px, &py, &pz, &tx, &ty, &tz, &fov) != 7) return false;

    *out_pos = (Vector3){ px, py, pz };
    *out_target = (Vector3){ tx, ty, tz };
    if (fov >= 15.0f && fov <= 110.0f) *out_fov = fov;
    return true;
}

bool GuardarCamaraInicial(const char *path, Vector3 pos, Vector3 target, float fov) {
    char args[256];
    snprintf(args, sizeof(args), "%.4f %.4f %.4f %.4f %.4f %.4f %.2f",
             pos.x, pos.y, pos.z, target.x, target.y, target.z, fov);
    bool ok = ConfigGuardarLinea(path, CFG_CLAVE_CAMARA, args);
    if (ok) TraceLog(LOG_INFO, "CAMARA guardada en %s: %s", path, args);
    return ok;
}

// ---------------------------------------------------------------------------
// Ubicacion de modelo (clave MODELO_INICIAL / MODELO_FINAL)
// ---------------------------------------------------------------------------
bool CargarUbicacionModelo(const char *path, const char *clave, Vector3 *out_pos, float *out_scale, float *out_rot_x, float *out_rot_y) {
    char args[256];
    if (!ConfigBuscarLinea(path, clave, args, sizeof(args))) return false;

    float x, y, z, scale = 1.0f, rx = 0.0f, ry = 0.0f;
    int count = sscanf(args, "%f %f %f %f %f %f", &x, &y, &z, &scale, &rx, &ry);
    if (count < 3) return false;

    *out_pos = (Vector3){ x, y, z };
    if (count >= 4 && scale > 0.0f) *out_scale = scale;
    if (count >= 5) *out_rot_x = rx;
    if (count >= 6) *out_rot_y = ry;
    return true;
}

bool GuardarUbicacionModelo(const char *path, const char *clave, Vector3 pos, float scale, float rot_x, float rot_y) {
    char args[256];
    snprintf(args, sizeof(args), "%.4f %.4f %.4f %.4f %.2f %.2f", pos.x, pos.y, pos.z, scale, rot_x, rot_y);
    bool ok = ConfigGuardarLinea(path, clave, args);
    if (ok) TraceLog(LOG_INFO, "%s guardado en %s: %s", clave, path, args);
    return ok;
}

// ---------------------------------------------------------------------------
// Area de juego
// ---------------------------------------------------------------------------
bool CargarAreaGuardada(const char *path, float *min_x, float *max_x, float *min_z, float *max_z) {
    char args[256];
    if (!ConfigBuscarLinea(path, CFG_CLAVE_AREA, args, sizeof(args))) return false;

    float x0, x1, z0, z1;
    if (sscanf(args, "%f %f %f %f", &x0, &x1, &z0, &z1) != 4) return false;

    *min_x = fminf(x0, x1);
    *max_x = fmaxf(x0, x1);
    *min_z = fminf(z0, z1);
    *max_z = fmaxf(z0, z1);
    return true;
}

bool GuardarAreaJuego(const char *path, float min_x, float max_x, float min_z, float max_z) {
    char args[256];
    snprintf(args, sizeof(args), "%.4f %.4f %.4f %.4f", min_x, max_x, min_z, max_z);
    bool ok = ConfigGuardarLinea(path, CFG_CLAVE_AREA, args);
    if (ok) TraceLog(LOG_INFO, "AREA guardada en %s: %s", path, args);
    return ok;
}
