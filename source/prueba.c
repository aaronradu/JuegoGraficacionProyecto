import os
import bpy

obj = bpy.context.active_object
NOMBRE_ARCHIVO = "rostro.txt"

if obj is None:
  raise Exception("No hay ningún objeto seleccionado.")
if obj.type != "MESH":
  raise Exception("El objeto seleccionado no es una malla.")
if obj.data.shape_keys is None:
  raise Exception("El objeto no tiene Shape Keys.")

key_blocks = obj.data.shape_keys.key_blocks
if "Basis" not in key_blocks:
  raise Exception("Se requiere un Shape Key llamado 'Basis'.")

shape_keys = [key_blocks["Basis"]] + [
    k for k in key_blocks if k.name != "Basis"
]

mesh = obj.data.copy()
mesh.calc_loop_triangles()

uv_layer = mesh.uv_layers.active.data if mesh.uv_layers.active else None

vert_map = {}
unique_verts = []
triangles = []

for tri in mesh.loop_triangles:
  tri_indices = []
  for loop_idx in tri.loops:
    v_idx = mesh.loops[loop_idx].vertex_index
    if uv_layer is not None:
      uv = uv_layer[loop_idx].uv
      u, v = float(uv.x), float(uv.y)
    else:
      u, v = 0.0, 0.0

    key = (v_idx, round(u, 6), round(v, 6))
    if key not in vert_map:
      vert_map[key] = len(unique_verts)
      unique_verts.append((v_idx, u, v))
    tri_indices.append(vert_map[key])
  triangles.append(tuple(tri_indices))


def blender_to_opengl(co):
  # Blender (Z arriba) -> OpenGL / Raylib (Y arriba)
  return float(co.x), float(co.z), float(-co.y)


num_vertices = len(unique_verts)
num_triangulos = len(triangles)
num_shapes = len(shape_keys)

base_dir = bpy.path.abspath("//") or os.path.expanduser("~")
ruta = os.path.join(base_dir, NOMBRE_ARCHIVO)

with open(ruta, "w", encoding="utf-8") as f:
  f.write(f"{num_vertices} {num_triangulos} {num_shapes}\n")

  for sk in shape_keys:
    etiqueta = sk.name.upper().replace(" ", "_")
    f.write(f"SHAPE {etiqueta}\n")
    for v_idx, u, v in unique_verts:
      x, y, z = blender_to_opengl(sk.data[v_idx].co)
      f.write(f"{x:.6f} {y:.6f} {z:.6f} {u:.6f} {v:.6f}\n")

  f.write("TRIANGLES\n")
  for a, b, c in triangles:
    f.write(f"{a} {b} {c}\n")

bpy.data.meshes.remove(mesh)

print(f"Objeto:     {obj.name}")
print(f"Vértices:   {num_vertices}")
print(f"Triángulos: {num_triangulos}")
print(f"Shape Keys: {[sk.name for sk in shape_keys]}")
print(f"Archivo:    {ruta}")
