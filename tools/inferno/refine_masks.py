from PIL import Image
import numpy as np,cv2
from scipy.ndimage import distance_transform_edt, binary_fill_holes
from pathlib import Path
root=Path(__file__).resolve().parents[2]; p=root/'artwork'; im=np.array(Image.open(p/'inferno_original.png').convert('RGB')); ids=np.array(Image.open(p/'inferno_layer_ids.png').convert('L'))
# Independent refinement of source silhouettes against sky, leaving all internal
# scenery-to-scenery depth assignments as originally authored.
# Limit edits to a 32px band around original sky boundary.
fg=ids!=0
inside=distance_transform_edt(fg); outside, nearest=distance_transform_edt(~fg,return_indices=True)
# Treat fine tentacles and ruins with tighter core; far skyline needs wide refinement.
nearest_id=ids[nearest[0],nearest[1]]
core=np.where(ids==1,23,np.where(np.isin(ids,[5,6]),14,6))
band=np.where(nearest_id==1,32,np.where(np.isin(nearest_id,[5,6]),24,16))
mask=np.where(fg,cv2.GC_PR_FGD,cv2.GC_PR_BGD).astype(np.uint8)
mask[fg&(inside>=core)]=cv2.GC_FGD;mask[~fg&(outside>=band)]=cv2.GC_BGD
# Preserve lower lava landscape (not a sky edge).
mask[fg&(np.indices(ids.shape)[0]>450)]=cv2.GC_FGD
bgmodel=np.zeros((1,65),np.float64);fgmodel=bgmodel.copy()
cv2.setRNGSeed(7367)
cv2.grabCut(cv2.cvtColor(im,cv2.COLOR_RGB2BGR),mask,None,bgmodel,fgmodel,5,cv2.GC_INIT_WITH_MASK)
newfg=(mask==cv2.GC_FGD)|(mask==cv2.GC_PR_FGD)
# Leave near terrain and lower artwork intact. Assign newly recovered silhouettes
# to the nearest original non-sky group, never synthesize a new color.
newids=ids.copy();newids[fg&~newfg]=0;newids[~fg&newfg]=nearest_id[~fg&newfg]
Image.fromarray(newids).save(p/'inferno_layer_ids_refined.png')
out=im.copy();out[newids==0]=[55,10,12];Image.fromarray(out).resize((1440,480)).save(root/'validation/inferno_refined_silhouettes.png')
print('removed',np.sum(fg&~newfg),'added',np.sum(~fg&newfg),'per layer',[(i,int((newids==i).sum()-(ids==i).sum())) for i in range(11)])
