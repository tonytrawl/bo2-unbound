from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'source/main.cpp').read_text(encoding='utf-8')
def section(a,b):
    start=source.index(a)
    return source[start:source.index(b,start)]
platform=(root/'source/platform.cpp').read_text(encoding='utf-8')
start=platform.index('std::string serializePluginRelease(')
end=platform.index('\n}',start)+2
text=platform[start:end]+'\n'+section('struct PluginRuntime {','\nstd::string lowerKey(')+section('bool parsePluginFeedText(','\nbool fetchTrustedPluginRelease(')+section('bool openWorkshop(','\nbool downloadAndInstallPlugin(')
with tempfile.TemporaryDirectory(prefix='hq-workshop-overview-') as temporary:
    temporary=Path(temporary)
    (temporary/'workshop_inventory_flow_impl.inc').write_text(text,encoding='utf-8')
    binary=temporary/'workshop-inventory-flow-tests'
    subprocess.run(['c++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-I'+str(temporary),'-I'+str(root/'include'),'-I'+str(root/'source'),str(root/'tests/workshop_inventory_flow_tests.cpp'),str(root/'source/model.cpp'),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True,timeout=30)
