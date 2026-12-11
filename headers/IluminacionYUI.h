#ifndef ILUMINACION_Y_UI_H
#define ILUMINACION_Y_UI_H

#include <stdbool.h>
#include "raylib.h"
#include "MapaGLB.h"
#include "FisicaCombate.h"

typedef struct {
    Shader shader;
    int loc_dir_luz;   // direccion HACIA el sol
    int loc_color_luz;
    int loc_ambiente;
    bool ok;
} ShaderLuz;

ShaderLuz CargarShaderLuzSol(void);
void ActualizarShaderLuzSol(const ShaderLuz *luz, Vector3 dir_hacia_sol);
void DescargarShaderLuzSol(ShaderLuz *luz);

Color CalcularTintLuzSol(Color base, Vector3 normal_approx, Vector3 dir_hacia_sol);
void DibujarManoObstaculo(const GlbMapScene *mano_scene, const ManoObstaculo *m, Vector3 dir_hacia_sol);
void DibujarSombraEnSuelo(Vector3 obj_pos, float radio_x, float radio_z, float y_suelo, Vector3 dir_sol);
void DibujarSolYDireccion(Vector3 pos_sol, Vector3 *out_dir_sol, Vector3 *out_dir_hacia_sol);

bool DibujarBotonUI(Rectangle rect, const char *texto, Color base_col, Color hover_col, Color texto_col);
void DibujarCuadroDialogo(const char *hablante, const char *linea1, const char *linea2, Color color_borde, float tiempo_anim);
void DibujarBarraVidaPollo(float vida_actual, float vida_max);
void DibujarBarraVidaJefe(float vida_actual, float vida_max, int ronda_actual, int total_rondas);
void DibujarBarraObjetivoGallina(int ronda_actual, int total_rondas, float tiempo_restante, float tiempo_max);

#endif // ILUMINACION_Y_UI_H
