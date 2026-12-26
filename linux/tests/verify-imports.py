"""Static import and export compatibility with the game's actual prefix."""
import os, re, struct, sys, subprocess
from pathlib import Path
proton = Path(os.environ["P"])/"drive_c/windows/system32"
game = Path(os.environ["D"])/"Binaries/Win64"
def readobj(*args):
    return subprocess.check_output(["llvm-readobj",*args],text=True)
def exports(image):
    return set(re.findall(r'^  Name: (\S+)$', readobj('--coff-exports',image),re.MULTILINE))
def section(image,name):
    data=image.read_bytes()
    pe=struct.unpack_from('<I',data,60)[0]
    sections=struct.unpack_from('<H',data,pe+6)[0]
    first=pe+24+struct.unpack_from('<H',data,pe+20)[0]
    for i in range(sections):
        nm,_,_,size,offset=struct.unpack_from("<8sIIII",data,first+40*i)
        if nm.rstrip(b"\0")==name:
            return data[offset:offset+size]
    raise ValueError(name)
def apisets(image):
    table=section(image,b".apiset")
    version,_,_,count,entries=struct.unpack_from('<5I',table)
    assert version==6
    def wide(start,length):
        return table[start:start+length].decode("utf-16le").lower()
    result={}
    for i in range(count):
        _,offset,length,_,values,n=struct.unpack_from('<6I',table,entries+24*i)
        for j in range(n):
            _,_,alias_size,target,l=struct.unpack_from('<5I',table,values+j*20)
            if alias_size==0 and l:
                result[wide(offset,length)+'.dll']=wide(target,l)
    return result
mapping=apisets(proton/"apisetschema.dll")
libs = {x.name.lower():x for parent in (proton, game) for x in parent.iterdir() if x.suffix.lower()=='.dll'}
cached={}
assert "wine_get_version" in exports(libs["ntdll.dll"])
for dll in map(Path, sys.argv[1:]):
    header=readobj('--file-headers',dll)
    assert 'IMAGE_FILE_MACHINE_AMD64' in header and 'IMAGE_FILE_DLL' in header and 'IMAGE_DLL_CHARACTERISTICS_NX_COMPAT' in header and 'IMAGE_DLL_CHARACTERISTICS_DYNAMIC_BASE' in header
    assert exports(dll)=={'WolperQueryModule'},exports(dll)
    count=0;deps=0;missing=[]
    for group in readobj('--coff-imports',dll).split('Import {')[1:]:
        name=re.search('Name: (.*)',group)[1].lower().strip()
        library=mapping.get(name,name)
        deps+=1
        if library not in libs:
            missing.append([name,'library'])
            continue
        if library not in cached:cached[library]=exports(libs[library])
        for symbol in re.findall(r'  Symbol: (\S+) \(',group):
            count+=1
            if symbol not in cached[library]: missing.append([library,symbol])
    print(dll.name, count,'named imports from',deps,'libraries and API sets. Unresolved:',missing)
    assert count>150 and not missing
