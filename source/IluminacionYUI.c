#include "IluminacionYUI.h"
#include <math.h>
#include <string.h>
#include "raymath.h"
#include "rlgl.h"

// Iluminacion por pixel con las NORMALES del modelo (luz direccional + ambiente).
// Usa los uniforms estandar de raylib: mvp, matNormal, colDiffuse, texture0.
static const char *VS_LUZ =
    "#version 330\n"
    "in vec3 vertexPosition;\n"
    "in vec2 vertexTexCoord;\n"
    "in vec3 vertexNormal;\n"
    "in vec4 vertexColor;\n"
    "uniform mat4 mvp;\n"
    "uniform mat4 matNormal;\n"
    "out vec2 fragTexCoord;\n"
    "out vec3 fragNormal;\n"
    "out vec4 fragColor;\n"
    "void main() {\n"
    "    fragTexCoord = vertexTexCoord;\n"
    "    fragColor = vertexColor;\n"
    "    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));\n"
    "    gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
    "}\n";

static const char *FS_LUZ =
    "#version 330\n"
    "in vec2 fragTexCoord;\n"
    "in vec3 fragNormal;\n"
    "in vec4 fragColor;\n"
    "uniform sampler2D texture0;\n"
    "uniform vec4 colDiffuse;\n"
    "uniform vec3 lightDir;\n"
    "uniform vec3 lightColor;\n"
    "uniform vec3 ambient;\n"
    "out vec4 finalColor;\n"
    "void main() {\n"
    "    vec4 texel = texture(texture0, fragTexCoord);\n"
    "    vec3 n = normalize(fragNormal);\n"
    "    if (!gl_FrontFacing) n = -n;\n"
    "    float ndl = max(dot(n, normalize(lightDir)), 0.0);\n"
    "    vec3 luz = ambient + lightColor * ndl;\n"
    "    vec4 base = texel * colDiffuse * fragColor;\n"
    "    finalColor = vec4(base.rgb * luz, base.a);\n"
    "}\n";

ShaderLuz CargarShaderLuzSol(void) {
    ShaderLuz l = { 0 };
    l.shader = LoadShaderFromMemory(VS_LUZ, FS_LUZ);
    l.ok = (l.shader.id != rlGetShaderIdDefault());
    if (!l.ok) {
        TraceLog(LOG_WARNING, "No se pudo compilar el shader de luz; se usara el tint falso");
        return l;
    }
    l.loc_dir_luz   = GetShaderLocation(l.shader, "lightDir");
    l.loc_color_luz = GetShaderLocation(l.shader, "lightColor");
    l.loc_ambiente  = GetShaderLocation(l.shader, "ambient");

    Vector3 color = { 1.00f, 0.95f, 0.85f };
    Vector3 amb   = { 0.35f, 0.38f, 0.45f };
    SetShaderValue(l.shader, l.loc_color_luz, &color, SHADER_UNIFORM_VEC3);
    SetShaderValue(l.shader, l.loc_ambiente,  &amb,   SHADER_UNIFORM_VEC3);
    return l;
}

void ActualizarShaderLuzSol(const ShaderLuz *luz, Vector3 dir_hacia_sol) {
    if (!luz || !luz->ok) return;
    Vector3 d = Vector3Normalize(dir_hacia_sol);
    SetShaderValue(luz->shader, luz->loc_dir_luz, &d, SHADER_UNIFORM_VEC3);
}

void DescargarShaderLuzSol(ShaderLuz *luz) {
    if (luz && luz->ok) UnloadShader(luz->shader);
    if (luz) memset(luz, 0, sizeof(*luz));
}

Color CalcularTintLuzSol(Color base, Vector3 normal_approx, Vector3 dir_hacia_sol) {
    float ndotl = fmaxf(0.0f, Vector3DotProduct(Vector3Normalize(normal_approx), Vector3Normalize(dir_hacia_sol)));
    float luz = 0.55f + 0.45f * ndotl;
    float r = Clamp((base.r / 255.0f) * luz * 1.04f, 0.0f, 1.0f);
    float g = Clamp((base.g / 255.0f) * luz * 1.00f, 0.0f, 1.0f);
    float b = Clamp((base.b / 255.0f) * luz * 0.90f, 0.0f, 1.0f);
    return (Color){
        (unsigned char)(r * 255.0f),
        (unsigned char)(g * 255.0f),
        (unsigned char)(b * 255.0f),
        base.a
    };
}

void DibujarManoObstaculo(const GlbMapScene *mano_scene, const ManoObstaculo *m, Vector3 dir_hacia_sol) {
    if (!mano_scene || mano_scene->model.meshCount == 0 || !m || !m->activa) return;

    float base_scale = mano_scene->scale * m->escala_visual;
    float sx = base_scale;
    float sy = base_scale;
    float sz = (m->espejo_eje_mov ? -1.0f : 1.0f) * base_scale;

    Matrix mat_scale = MatrixScale(sx, sy, sz);
    Matrix mat_rot_z = MatrixRotateZ(DEG2RAD * m->rot_z);
    Matrix mat_trans = MatrixTranslate(m->pos.x, m->pos.y, m->pos.z);

    Model temp = mano_scene->model;
    temp.transform = MatrixMultiply(MatrixMultiply(mat_scale, mat_rot_z), mat_trans);

    Vector3 normal_mano = { 0.0f, 0.7f, (m->dir > 0) ? 0.7f : -0.7f };
    bool con_shader = (temp.materialCount > 0 && temp.materials[0].shader.id != rlGetShaderIdDefault());
    Color tint_luz = con_shader ? WHITE : CalcularTintLuzSol(WHITE, normal_mano, dir_hacia_sol);
    DrawModel(temp, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, tint_luz);
}

void DibujarSombraEnSuelo(Vector3 obj_pos, float radio_x, float radio_z, float y_suelo, Vector3 dir_sol) {
    float dy = fmaxf(0.05f, obj_pos.y - y_suelo);
    float offset_x = -dir_sol.x * dy * 0.65f;
    float offset_z = -dir_sol.z * dy * 0.65f;

    Vector3 centro = { obj_pos.x + offset_x, y_suelo + 0.02f, obj_pos.z + offset_z };
    Color sombra_col = (Color){ 10, 12, 18, 130 };

    rlDisableBackfaceCulling();
    rlPushMatrix();
    rlTranslatef(centro.x, centro.y, centro.z);
    rlScalef(radio_x, 1.0f, radio_z);

    const int segmentos = 20;
    rlBegin(RL_TRIANGLES);
    rlColor4ub(sombra_col.r, sombra_col.g, sombra_col.b, sombra_col.a);
    for (int i = 0; i < segmentos; i++) {
        float a0 = (2.0f * PI * i) / segmentos;
        float a1 = (2.0f * PI * (i + 1)) / segmentos;
        rlVertex3f(0.0f, 0.0f, 0.0f);
        rlVertex3f(cosf(a0), 0.0f, sinf(a0));
        rlVertex3f(cosf(a1), 0.0f, sinf(a1));
    }
    rlEnd();

    rlPopMatrix();
    rlEnableBackfaceCulling();
}

void DibujarSolYDireccion(Vector3 pos_sol, Vector3 *out_dir_sol, Vector3 *out_dir_hacia_sol) {
    Vector3 hacia_sol = Vector3Normalize(pos_sol);
    Vector3 dir = Vector3Normalize(Vector3Negate(pos_sol));
    if (out_dir_sol) *out_dir_sol = dir;
    if (out_dir_hacia_sol) *out_dir_hacia_sol = hacia_sol;

    DrawSphere(pos_sol, 1.2f, (Color){ 255, 235, 150, 255 });
    DrawSphereWires(pos_sol, 1.38f, 12, 12, GOLD);
}

bool DibujarBotonUI(Rectangle rect, const char *texto, Color base_col, Color hover_col, Color texto_col) {
    Vector2 mouse = GetMousePosition();
    bool hover = CheckCollisionPointRec(mouse, rect);
    Color col = hover ? hover_col : base_col;

    DrawRectangleRec(rect, col);
    DrawRectangleLinesEx(rect, 2.0f, RAYWHITE);

    int font_size = 20;
    int tw = MeasureText(texto, font_size);
    int tx = (int)(rect.x + (rect.width - tw) * 0.5f);
    int ty = (int)(rect.y + (rect.height - font_size) * 0.5f);
    DrawText(texto, tx, ty, font_size, texto_col);

    return hover && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
}

void DibujarCuadroDialogo(const char *hablante, const char *linea1, const char *linea2, Color color_borde, float tiempo_anim) {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    int margin_x = 55;
    int box_w = sw - margin_x * 2;
    int box_h = 132;
    int box_x = margin_x;
    int box_y = sh - box_h - 28;

    DrawRectangle(box_x, box_y, box_w, box_h, Fade((Color){ 14, 18, 28, 255 }, 0.90f));
    DrawRectangleLinesEx((Rectangle){ (float)box_x, (float)box_y, (float)box_w, (float)box_h }, 3.0f, color_borde);

    if (hablante && hablante[0] != '\0') {
        int tag_w = MeasureText(hablante, 20) + 28;
        int tag_h = 32;
        int tag_x = box_x + 18;
        int tag_y = box_y - tag_h + 4;
        DrawRectangle(tag_x, tag_y, tag_w, tag_h, color_borde);
        DrawRectangleLines(tag_x, tag_y, tag_w, tag_h, RAYWHITE);
        DrawText(hablante, tag_x + 14, tag_y + 6, 20, BLACK);
    }

    if (linea1 && linea1[0] != '\0') {
        DrawText(linea1, box_x + 24, box_y + 24, 22, RAYWHITE);
    }
    if (linea2 && linea2[0] != '\0') {
        DrawText(linea2, box_x + 24, box_y + 56, 22, RAYWHITE);
    }

    bool parpadeo = ((int)(tiempo_anim * 2.5f) % 2) == 0;
    Color hint_col = parpadeo ? GOLD : LIGHTGRAY;
    const char *hint = "Presiona ESPACIO para continuar >>";
    int hw = MeasureText(hint, 16);
    DrawText(hint, box_x + box_w - hw - 20, box_y + box_h - 26, 16, hint_col);
}

void DibujarBarraVidaPollo(float vida_actual, float vida_max) {
    float ratio = (vida_max > 0.0f) ? Clamp(vida_actual / vida_max, 0.0f, 1.0f) : 0.0f;
    int x = 15;
    int y = 72;
    int ancho = 240;
    int alto = 22;

    DrawRectangle(x, y, ancho, alto, (Color){ 40, 45, 55, 255 });
    Color color_vida = (ratio > 0.5f) ? GREEN : (ratio > 0.25f ? ORANGE : RED);
    DrawRectangle(x + 2, y + 2, (int)((ancho - 4) * ratio), alto - 4, color_vida);
    DrawRectangleLines(x, y, ancho, alto, RAYWHITE);
    DrawText(TextFormat("Vida Pollo: %.0f / %.0f", vida_actual, vida_max), x + 8, y + 3, 16, RAYWHITE);
}

void DibujarBarraVidaJefe(float vida_actual, float vida_max, int ronda_actual, int total_rondas) {
    float ratio = (vida_max > 0.0f) ? Clamp(vida_actual / vida_max, 0.0f, 1.0f) : 0.0f;
    int ancho = 360;
    int alto = 24;
    int x = (GetScreenWidth() - ancho) / 2;
    int y = 18;

    DrawRectangle(x, y, ancho, alto, (Color){ 45, 25, 30, 255 });
    DrawRectangle(x + 2, y + 2, (int)((ancho - 4) * ratio), alto - 4, MAROON);
    DrawRectangleLines(x, y, ancho, alto, GOLD);
    DrawText(TextFormat("Ronda %d/%d - Jefe: %.0f / %.0f", ronda_actual, total_rondas, vida_actual, vida_max),
             x + 10, y + 4, 16, RAYWHITE);
}

void DibujarBarraObjetivoGallina(int ronda_actual, int total_rondas, float tiempo_restante, float tiempo_max) {
    float ratio = (tiempo_max > 0.0f) ? Clamp(tiempo_restante / tiempo_max, 0.0f, 1.0f) : 0.0f;
    int ancho = 380;
    int alto = 24;
    int x = (GetScreenWidth() - ancho) / 2;
    int y = 18;

    DrawRectangle(x, y, ancho, alto, (Color){ 25, 40, 58, 255 });
    Color col_bar = (ratio > 0.35f) ? SKYBLUE : ORANGE;
    DrawRectangle(x + 2, y + 2, (int)((ancho - 4) * ratio), alto - 4, col_bar);
    DrawRectangleLines(x, y, ancho, alto, GOLD);
    DrawText(TextFormat("Gaviota R%d/%d - Acierta a la Gallina (%.1fs)", ronda_actual, total_rondas, tiempo_restante),
             x + 10, y + 4, 15, RAYWHITE);
}
