import os,sys,bpy
HERE=r'D:\KIDE\tools\ac-star\art'
sys.path.insert(0,HERE)
import render_star_candidates as art
art.clear()
obj=art.make_star(0.42,0.22,1.20,0.075,0.045)
obj.data.materials.append(art.make_material('#FFFFFF',0.82,0.08))
art.setup('soft')
bpy.context.scene.render.filepath=os.path.join(HERE,'neutral','neutral_star.png')
bpy.ops.render.render(write_still=True)
print('NEUTRAL_DONE')
