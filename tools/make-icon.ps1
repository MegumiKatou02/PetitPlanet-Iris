param(
    [string]$Source='assets\meguri-icon1.png',
    [string]$Output='src\meguri_icon.inl',
    [int]$Width=192,
    [int]$Height=128
)
$ErrorActionPreference='Stop'
# Regenerate the embedded menu brand icon (src/meguri_icon.inl) from a PNG.
# The image is resized to Width x Height RGBA (LANCZOS) and the alpha channel is
# set to the pixel brightness (max of R,G,B): black background becomes transparent
# and the glow fades out. Needs Python with Pillow and numpy.
$root=Split-Path $PSScriptRoot -Parent
function Resolve-RepoPath([string]$p) { if([System.IO.Path]::IsPathRooted($p)){ $p } else { Join-Path $root $p } }
$inPath=Resolve-RepoPath $Source
$outPath=Resolve-RepoPath $Output
if(!(Test-Path -LiteralPath $inPath)){ throw "Input image not found: $inPath" }
$py=@'
import sys
src,dst,w,h=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4])
try:
    from PIL import Image
    import numpy as np
except ImportError as e:
    sys.exit("Python is missing Pillow or numpy: %s" % e)
im=Image.open(src)
if im.mode!='RGB': im=im.convert('RGB')
ow,oh=im.size
if abs(ow*h-oh*w)>max(ow,oh):
    print("WARN: source ratio %dx%d is not %d:%d; the icon may look stretched or cropped in the header" % (ow,oh,w,h),file=sys.stderr)
a=np.asarray(im.resize((w,h),Image.LANCZOS)).astype(np.float32)
rgba=np.zeros((h,w,4),np.uint8)
rgba[...,:3]=np.clip(np.rint(a),0,255).astype(np.uint8)
rgba[...,3]=np.clip(np.rint(a.max(axis=2)),0,255).astype(np.uint8)
data=rgba.tobytes()
name=src.replace('\\','/').rsplit('/',1)[-1]
lines=[
 '// Generated from assets/%s (%dx%d RGBA, alpha = luminance).' % (name,w,h),
 '// Embedded so the menu has no runtime asset dependency.',
 '#pragma once',
 'namespace gm { namespace icon {',
 'inline constexpr unsigned IconWidth=%d, IconHeight=%d;' % (w,h),
 'inline constexpr unsigned char IconRgba[%d]={' % len(data),
]
for i in range(0,len(data),32):
    lines.append(','.join(str(b) for b in data[i:i+32])+',')
lines+=['};','}}']
with open(dst,'w',newline='\n') as f: f.write('\n'.join(lines)+'\n')
print("%s (%d bytes, %dx%d) -> %s" % (src,len(data),w,h,dst))
'@
$py | & python - $inPath $outPath $Width $Height
if($LASTEXITCODE -ne 0){ throw "Icon generation failed (python exited $LASTEXITCODE)" }
