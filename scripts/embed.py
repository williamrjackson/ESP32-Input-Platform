from pathlib import Path
Import('env')
root = Path(env.subst('$PROJECT_DIR'))
html = (root / 'web/index.html').read_text(encoding='utf-8')
(root / 'src/web.h').write_text('#pragma once\n#include <Arduino.h>\nconst char PAGE[] PROGMEM = R"WEBPAGE(' + html + ')WEBPAGE";\n', encoding='utf-8')
