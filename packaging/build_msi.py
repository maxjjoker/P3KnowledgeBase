from pathlib import Path
import os,ctypes as c,uuid,shutil
import msilib as m,msilib.schema as schema,msilib.sequence as seq
import argparse
ap=argparse.ArgumentParser(description="Build the 64-bit P3 release MSI with Python 3.12 for Windows.")
ap.add_argument("--exe",type=Path,required=True)
ap.add_argument("--qt",type=Path,required=True)
ap.add_argument("--mingw",type=Path,required=True)
args=ap.parse_args()
if not __debug__:
    raise RuntimeError("Run Python without -O to enable package validation.")
work=Path(__file__).resolve().parent
out=work.parent/"docs"
stage=work.parent/"dist"/("build-"+uuid.uuid4().hex[:10])
root=stage/"runtime"
root.mkdir(parents=True)
def copy(src,rel):
    dst=root/rel
    dst.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(src,dst)
copy(args.exe,"P3KnowledgeBase.exe")
copy(args.exe.with_name("P3Server.exe"),"P3Server.exe")
copy(work/"qt.conf","qt.conf")
for dll in ("Qt6Core","Qt6Gui","Qt6Widgets","Qt6Sql","Qt6Network"):
    copy(args.qt/"bin"/(dll+".dll"),dll+".dll")
for plugin in ("platforms/qwindows.dll","imageformats/qico.dll","imageformats/qjpeg.dll",
               "sqldrivers/qsqlite.dll","styles/qmodernwindowsstyle.dll"):
    copy(args.qt/"plugins"/plugin,plugin)
for dll in ("libgcc_s_seh-1.dll","libstdc++-6.dll","libwinpthread-1.dll"):
    copy(args.mingw/"bin"/dll,dll)
shutil.copytree(work/"notices",root/"notices")
os.chdir(stage)
os.environ['TMP']=os.environ['TEMP']=str(stage)
name='P3 知识库'
prod='{EB8D8BC2-E3B4-445B-85F3-25A0A5556B3F}'
upgrade='{72545C38-FD8B-464F-8385-92994A93E276}'
dest='P3KnowledgeBase_0.5.0_Setup.msi'
db=m.init_database(dest,schema,'P3 Knowledge Base',prod,'0.5.0','P3 Team')
db.Close()
lib=c.WinDLL('msi')
handle=c.c_uint()
assert lib.MsiOpenDatabaseW(str(stage/dest),c.c_void_p(1),c.byref(handle))==0
Path('page.idt').write_bytes(b'\r\n\r\n936\t_ForceCodepage\r\n')
assert lib.MsiDatabaseImportW(handle,str(stage),'page.idt')==0
assert lib.MsiDatabaseCommit(handle)==0
lib.MsiCloseHandle(handle)
db=m.OpenDatabase(dest,m.MSIDBOPEN_TRANSACT)
def sql(q):
 v=db.OpenView(q.replace('@',chr(96)));v.Execute(None);v.Close()
def add(t,*rows):
 m.add_data(db,t,list(rows))
sql("UPDATE @Property@ SET @Value@='2052' WHERE @Property@='ProductLanguage'")
sql("UPDATE @Property@ SET @Value@='"+name+"' WHERE @Property@='ProductName'")
si=db.GetSummaryInformation(20)
for k,v in [(m.PID_TEMPLATE,'x64;2052'),(m.PID_PAGECOUNT,500),(m.PID_WORDCOUNT,10),(m.PID_CODEPAGE,936),(m.PID_SUBJECT,"P3 Knowledge Base 0.5.0")]:si.SetProperty(k,v)
si.Persist()
del si
add("Property",*dict(UpgradeCode=upgrade,INSTALLLEVEL="1",ARPPRODUCTICON="P3.ico",ARPNOMODIFY="1",DefaultUIFont="Body",SecureCustomProperties="P3OLDER;P3NEWER;INSTALLDIR").items())
add("Upgrade",(upgrade,None,"0.5.0",None,768,None,"P3OLDER"),(upgrade,"0.5.0",None,None,2,None,"P3NEWER"))
add("LaunchCondition",('NOT P3NEWER','已安装更新版本。'),('VersionNT64 >= 601','需要 64 位 Windows。'))
add('Directory',('TARGETDIR',None,'SourceDir'),('LocalAppDataFolder','TARGETDIR','.'),('ProgramsLocal','LocalAppDataFolder','Programs'),('INSTALLDIR','ProgramsLocal','P3KB|P3KnowledgeBase'),('DesktopFolder','TARGETDIR','.'),('ProgramMenuFolder','TARGETDIR','.'))
add('Feature',('Main',None,name,None,1,1,'INSTALLDIR',0))
add('Icon',('P3.ico',m.Binary(str(work/'P3.ico'))))
cab=m.CAB('P3.cab')
dirs={'.':'INSTALLDIR'}
def directory(path):
 if path.as_posix() not in dirs:
    parent=directory(path.parent)
    key='D'+str(len(dirs))
    add("Directory",(key,parent,key+'|'+path.name))
    dirs[path.as_posix()]=key
 return dirs[path.as_posix()]
def guid(item):
 return '{'+str(uuid.uuid5(uuid.UUID(upgrade),item)).upper()+'}'
paths={}
for f in root.rglob('*'):
 if f.is_file() and (f.suffix=='.dll' or f.name in ('P3KnowledgeBase.exe','P3Server.exe','qt.conf') or f.relative_to(root).parts[0]=='notices'):
    paths[f.relative_to(root)]=f
for title in ['使用说明书','ABCD模块答辩稿','四人答辩速查表']:
 for suffix in ['docx','pdf']:
    f=out/('P3知识库系统_'+title+'_v0.5.0.'+suffix)
    assert f.is_file() and f.stat().st_size>0
    paths[Path('docs')/f.name]=f
assert len(paths)==27
for i,(rel,f) in enumerate(sorted(paths.items()),1):
 comp='Comp'+str(i)
 fid='File'+str(i)
 key='Reg'+str(i)
 add('Component',(comp,guid("050/"+rel.as_posix()),directory(rel.parent),260,None,key))
 add('Registry',(key,1,r'Software\P3KnowledgeBase\Install',rel.as_posix(),'[#'+fid+']',comp))
 add('FeatureComponents',('Main',comp))
 ext=rel.suffix[1:4].upper()
 fileName=('P%06d'%i)+('.'+ext if ext else '')+'|'+rel.name
 filename='payload%03d'%i
 shutil.copyfile(f,filename)
 idx,_=cab.append(filename,rel.name,fid)
 add('File',(fid,comp,fileName,f.stat().st_size,None,None,512,idx))
 if rel.name=='P3KnowledgeBase.exe':
    for folder,sid in [('DesktopFolder','Desk'),('ProgramMenuFolder','Menu')]:
        add('Shortcut',(sid,folder,'P3KB|'+name,comp,'[#'+fid+']',None,'打开个人笔记、搜索和关系图谱',None,'P3.ico',0,1,'INSTALLDIR'))
add('Registry',('P3Location',1,r'Software\P3KnowledgeBase\Install','Location','[INSTALLDIR]','Comp1'))
add('RegLocator',('P3LocationSearch',1,r'Software\P3KnowledgeBase\Install','Location',18))
add('AppSearch',('P3SAVEDDIR','P3LocationSearch'))
add('CustomAction',('RestoreLocation',51,'INSTALLDIR','[P3SAVEDDIR]'),('RecordLocation',51,'ARPINSTALLLOCATION','[INSTALLDIR]'))
for sequence in ['InstallExecuteSequence','InstallUISequence']:
 add(sequence,('RestoreLocation','P3SAVEDDIR AND (Installed OR (P3OLDER AND NOT INSTALLDIR))',750))
add('InstallExecuteSequence',('RecordLocation','NOT REMOVE',1100),*[(a,b,1550 if a=='RemoveExistingProducts' else (300 if a=='LaunchConditions' else n)) for a,b,n in seq.InstallExecuteSequence if a not in ['AllocateRegistrySpace','CCPSearch','RMCCPSearch']])
add('InstallUISequence',*[(a,b,300 if a=='LaunchConditions' else n) for a,b,n in seq.InstallUISequence if a not in ('CCPSearch','RMCCPSearch','ExitDialog','FatalError','UserExit')],('Welcome','NOT Installed AND NOT REMOVE',1230),('Wait','NOT Installed AND NOT REMOVE',1260),('Done','NOT Installed AND NOT REMOVE',-1),('Failure',None,-3))
add('TextStyle',('Body','Microsoft YaHei UI',9,0x473220,0),('Title','Microsoft YaHei UI',14,0x783718,1),('Brand','Microsoft YaHei UI',10,0xbb551b,1))
def dlg(key,title,detail,action,cancel=False):
 d=m.Dialog(db,key,50,50,365,203,3,'P3 知识库  ·  安装向导','OK','OK','Cancel' if cancel else 'OK')
 d.text('Brand',18,14,330,16,3,r'{\Brand}P3   /   知识库                                      0.5.0    ·    Windows 64 位')
 d.line('Top',0,40,365,1)
 d.text('Heading',18,53,326,24,3,r'{\Title}'+title)
 d.text('Desc',18,84,332,67,3,detail)
 d.line('Bottom',0,158,365,1)
 b=d.pushbutton('OK',204 if cancel else 277,169,70,23,3,action,'Cancel' if cancel else 'OK')
 b.event('EndDialog','Return')
 if cancel:d.pushbutton('Cancel',280,169,68,23,3,'取消','OK').event('EndDialog','Exit')
d=m.Dialog(db,'Welcome',50,50,392,237,3,'P3 知识库  ·  安装向导','Path','OK','Cancel')
d.text('Brand',18,13,355,19,3,r'{\Brand}P3   /   知识库                                       安装程序  0.5.0    ·    Windows 64 位')
d.line('Top',0,37,392,1)
d.text('Heading',18,47,356,23,3,r'{\Title}选择安装位置')
d.text('Hint',18,77,356,20,3,'选择可写的应用专用文件夹，或直接输入完整路径。')
d.control('Path','PathEdit',18,102,279,21,3,'INSTALLDIR',None,'Browse','应用程序的安装目录|')
d.pushbutton('Browse',303,101,71,23,3,'浏览…','OK').event('SpawnDialog','BrowseDir')
d.text('Notes',18,134,356,46,3,'安装后会在桌面和开始菜单创建快捷方式。个人笔记保留在原位置。\r\n更新前请关闭 P3 和已打开的文档。新版资料位于安装目录的 docs 文件夹。')
d.line('Bottom',0,191,392,1)
ok=d.pushbutton('OK',223,202,72,23,3,'安装','Cancel')
ok.event('SetTargetPath','INSTALLDIR','1',1)
ok.event('EndDialog','Return','1',2)
d.pushbutton('Cancel',302,202,72,23,3,'取消','Path').event('EndDialog','Exit')
b=m.Dialog(db,'BrowseDir',50,50,392,299,3,'浏览文件夹','Folders','Select','Cancel')
b.text('Heading',16,11,360,22,3,r'{\Title}选择应用文件夹')
b.control('Drives','DirectoryCombo',16,42,216,70,3+0x10000+0x20000,'INSTALLDIR',None,'Up',None)
b.pushbutton('Up',237,40,58,20,3,'上一级','New').event('DirectoryListUp','0')
b.pushbutton('New',300,40,76,20,3,'新建文件夹','Folders').event('DirectoryListNew','0')
b.control('Folders','DirectoryList',16,69,360,139,3,'INSTALLDIR',None,'Path',None)
b.control('Path','PathEdit',16,216,360,21,3,'INSTALLDIR',None,'Select',None)
b.line('Bottom',0,251,392,1)
choose=b.pushbutton('Select',224,263,72,23,3,'确定','Cancel')
choose.event('SetTargetPath','INSTALLDIR','1',1)
choose.event('EndDialog','Return','1',2)
back=b.pushbutton('Cancel',304,263,72,23,3,'取消','Drives')
back.event('Reset','0','1',1)
back.event('EndDialog','Return','1',2)
dlg('Done','安装完成','桌面启动 P3 知识库时，会自动启动本机后台 P3Server。\r\n\r\n程序已安装至  [INSTALLDIR]','完成')
dlg('Failure','安装未完成','请检查是否有可用的磁盘空间和写入权限，然后重新运行安装包。','关闭')
wait=m.Dialog(db,'Wait',50,50,365,124,1,'P3 知识库  ·  正在安装','Heading',None,None)
wait.text('Heading',18,17,325,25,3,r'{\Title}正在安装 P3 知识库')
wait.text('Hint',18,49,323,18,3,'正在复制应用文件并创建快捷方式，请稍候。')
wait.control('Progress','ProgressBar',18,80,326,13,1,None,None,None,None).mapping("SetProgress","Progress")
db.Commit()
tmp=stage/'payload.cab'
m.FCICreate(str(tmp),cab.files)
add('Media',(1,cab.index,None,'#P3.cab',None,None))
m.add_stream(db,'P3.cab',str(tmp))
db.Commit()
db.Close()
print(len(paths),'files',Path(dest).stat().st_size)
check=m.OpenDatabase(dest,m.MSIDBOPEN_READONLY)
for t in ["SELECT * FROM Property WHERE Property='ProductName'","SELECT Directory_, Name, Target FROM Shortcut"]:
 v=check.OpenView(t);v.Execute(None)
 while True:
    r=v.Fetch()
    if not r:break
    print([r.GetString(i+1) for i in range(r.GetFieldCount())])
 v.Close()
check.Close()


published=stage.parent/dest
shutil.copyfile(stage/dest,published)
print("Created",published)
