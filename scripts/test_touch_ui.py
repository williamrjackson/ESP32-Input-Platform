"""Build/run the LVGL UI headlessly; requires a C/C++ compiler and touch-s3 deps."""
from pathlib import Path
import os, subprocess, sys
root=Path(__file__).resolve().parents[1]
os.chdir(root)
build=root/'work/lvgl-host';build.mkdir(parents=True,exist_ok=True)
lvgl=root/'.pio/libdeps/touch-s3/lvgl'
if not lvgl.exists():raise SystemExit('Run pio run -e touch-s3 to install LVGL first')
includes=[root/'tests/lvgl-fakes',lvgl,root/'.pio/libdeps/touch-s3/ArduinoJson/src']
sources=list((lvgl/'src').rglob('*.c'))
windows=os.name=='nt'
objects=[]
for source in sources:
 obj=build/(source.stem+('.obj' if windows else '.o'));objects.append(obj)
 if obj.exists() and obj.stat().st_mtime>max(source.stat().st_mtime,(root/'include/lv_conf.h').stat().st_mtime,(root/'tests/lvgl-fakes/lv_conf.h').stat().st_mtime):continue
 cmd=(['cl','/nologo','/c','/O1','/std:c11','/DLV_CONF_INCLUDE_SIMPLE']+[f'/I{p}' for p in includes]+[str(source),f'/Fo{obj}']) if windows else ['gcc','-c','-Os','-DLV_CONF_INCLUDE_SIMPLE']+[f'-I{p}' for p in includes]+[str(source),'-o',str(obj)]
 r=subprocess.run(cmd,capture_output=True,text=True)
 if r.returncode:print(r.stdout,r.stderr);raise SystemExit(r.returncode)
test=root/'tests/touch_ui.test.cpp';exe=build/('touch-ui.exe' if windows else 'touch-ui')
cmd=(['cl','/nologo','/EHsc','/std:c++17','/DLV_CONF_INCLUDE_SIMPLE']+[f'/I{p}' for p in includes]+[str(test),f'/Fo{build}/',f'/Fe{exe}']+[str(o) for o in objects]) if windows else ['g++','-std=c++17','-DLV_CONF_INCLUDE_SIMPLE']+[f'-I{p}' for p in includes]+[str(test)]+[str(o) for o in objects]+['-lm','-o',str(exe)]
rsp=build/'link.rsp';rsp.write_text('\n'.join('"'+arg+'"' for arg in cmd[1:]),encoding='utf-8')
subprocess.run([cmd[0],'@'+str(rsp)],check=True)
subprocess.run([str(exe)],check=True)
