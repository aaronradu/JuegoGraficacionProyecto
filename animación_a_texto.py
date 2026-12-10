import bpy
import os

obj = bpy.context.active_object
NOMBRE_ARCHIVO = "rostro.txt"
SHAPE_KEYS = ["Basis", "happy","angry"]

if obj is None:
    raise Exception("No hay ningún objeto seleccionado.")

if obj.type != 'MESH':
    raise Exception("El objeto seleccionado no es una malla.")

if obj.data.shape_keys is None:
    raise Exception("El objeto no tiene Shape Keys.")

key_blocks = obj.data.shape_keys.key_blocks

for nombre in SHAPE_KEYS:
    if nombre not in key_blocks:
        raise Exception( f"No se encontró el Shape Key '{nombre}'.\n" f"Shape Keys disponibles: {[k.name for k in key_blocks]}")

basis = key_blocks["Basis"]
happy = key_blocks["happy"]
angry = key_blocks["angry"]

num_vertices = len(obj.data.vertices)

mesh = obj.data.copy()
mesh.calc_loop_triangles()

triangulos = []

for tri in mesh.loop_triangles:
    triangulos.append(( tri.vertices[0], tri.vertices[1], tri.vertices[2]))

num_triangulos = len(triangulos)
ruta = os.path.join(bpy.path.abspath("//"), NOMBRE_ARCHIVO)

with open(ruta, "w") as f:
    f.write(f"{num_vertices} {num_triangulos}\n")
    f.write("BASIS\n")
    for v in basis.data:
        f.write(f"{v.co.x:.6f} " f"{v.co.y:.6f} "  f"{v.co.z:.6f}\n")
    f.write("HAPPY\n")
    for v in happy.data:
        f.write(f"{v.co.x:.6f} " f"{v.co.y:.6f} " f"{v.co.z:.6f}\n"
        )
    f.write("ANGRY\n")
    for v in angry.data:
        f.write(
            f"{v.co.x:.6f} "
            f"{v.co.y:.6f} "
            f"{v.co.z:.6f}\n"
        )
    f.write("TRIANGLES\n")
    for a, b, c in triangulos:
        f.write(f"{a} {b} {c}\n")

bpy.data.meshes.remove(mesh)

print(f"Objeto:       {obj.name}")
print(f"Vértices:     {num_vertices}")
print(f"Triángulos:   {num_triangulos}")
print(f"Archivo:")
print(f"  {ruta}")
