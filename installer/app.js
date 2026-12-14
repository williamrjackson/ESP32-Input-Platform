const TOOLS_URL='https://unpkg.com/esp-web-tools@10.1.1/dist/web/install-button.js?module';
const EXPECTED=[['bootloader.bin',0],['partitions.bin',0x8000],['boot_app0.bin',0xe000],['firmware.bin',0x10000]];
export const BOARDS={
  s3:{label:'ESP32-S3 Super Mini',flashSizeMB:4,appSize:0x140000,config:0x290000,
    description:'Super Mini · 4 MB flash · physical GPIO, USB serial and keyboard',
    compatibility:'For the tested ESP32-S3 Super Mini with 4 MB flash.',
    restart:'After installation, tap RESET with BOOT released if the application does not start.'},
  'touch-s3':{label:'ES3C35P touchscreen',flashSizeMB:16,appSize:0x380000,config:0x710000,
    description:'ES3C35P · 16 MB flash · 3.5-inch ST77922 display and capacitive touch',
    compatibility:'Only for the tested LCDwiki ES3C35P / Hosyond 3.5-inch board (ST77922, 320×480, 16 MB flash, 8 MB OPI PSRAM). Other ESP32-S3 displays, including larger screens, need their own driver and pin profile.',
    restart:'After installation, disconnect all USB/battery power, then reconnect with BOOT released to reset the display.'}
};
function localURL(path,base){
  if(typeof path!=='string'||!path||path.includes('\\'))throw Error('Invalid firmware path');
  const root=new URL('./',base),url=new URL(path,root);
  if(url.origin!==root.origin||!url.pathname.startsWith(root.pathname))throw Error('Firmware must be hosted with this installer');
  return url;
}
export function validateCatalog(catalog,base){
  if(catalog.schemaVersion!==1||typeof catalog.version!=='string'||catalog.boards?.length!==2)throw Error('Invalid board catalog');
  const seen=new Set();
  for(const board of catalog.boards){
    const expected=Object.hasOwn(BOARDS,board.id)?BOARDS[board.id]:null;
    if(!expected||seen.has(board.id)||board.label!==expected.label||board.flashSizeMB!==expected.flashSizeMB)throw Error('Invalid board entry');
    const url=localURL(board.release,base),root=new URL('./',base);
    if(!url.pathname.startsWith(root.pathname+'firmware/'+board.id+'/')||!url.pathname.endsWith('/release.json'))throw Error('Invalid board release location');
    seen.add(board.id);
  }
  return catalog;
}
export function validatePackage(release,manifest,base,boardId=release.boardId){
  const board=Object.hasOwn(BOARDS,boardId)?BOARDS[boardId]:null;
  if(!board||release.boardId!==boardId||release.chipFamily!=='ESP32-S3'||release.flashSizeMB!==board.flashSizeMB||typeof release.version!=='string')throw Error('Unsupported firmware release for selected board');
  const manifestURL=localURL(release.manifest,base);
  localURL(release.download,base);localURL(release.checksums,base);
  const prefix=new URL('./',base).pathname+'firmware/'+boardId+'/';
  if(!manifestURL.pathname.startsWith(prefix))throw Error('Manifest belongs to another board');
  if(manifest.name!==release.name||manifest.version!==release.version||manifest.new_install_prompt_erase!==true||manifest.new_install_improv_wait_time!==0)throw Error('Invalid install options');
  if(manifest.builds?.length!==1||manifest.builds[0].chipFamily!=='ESP32-S3')throw Error('Incorrect firmware target');
  const parts=manifest.builds[0].parts;
  if(parts?.length!==4||release.files?.length!==4)throw Error('Incomplete firmware package');
  const protectedSpans=[[0x9000,0xe000],[board.config,board.config+0x20000]];
  let end=0;
  for(let i=0;i<EXPECTED.length;i++){
    const [name,offset]=EXPECTED[i],part=parts[i],file=release.files[i];
    if(part.path!==name||part.offset!==offset||file.offset!==offset||!Number.isInteger(file.size)||file.size<=0||!/^[a-f0-9]{64}$/.test(file.sha256))throw Error('Invalid firmware section');
    if(localURL(file.path,base).href!==new URL(part.path,manifestURL).href)throw Error('Manifest and firmware paths differ');
    const high=offset+Math.ceil(file.size/4096)*4096;
    if(offset<end||high>board.flashSizeMB*0x100000||protectedSpans.some(([low,top])=>offset<top&&high>low)||(name==='firmware.bin'&&file.size>board.appSize))throw Error('Firmware overlaps configuration storage or exceeds app partition');
    end=high;
  }
  return {manifestURL:manifestURL.href,download:localURL(release.download,base).href,checksums:localURL(release.checksums,base).href};
}

export async function startInstaller({document,navigator,secureContext,base,fetch,crypto,loadTools,observeDialog}){
  const $=id=>document.getElementById(id),status=$('status'),button=$('connect'),installer=$('installer'),selector=$('board');
  let revision=0,catalog,busy=false,toolsPromise;
  const links=[['download','download'],['checksums','checksums']];
  const hideLinks=()=>{for(const [id] of links){$(id).hidden=true;$(id).removeAttribute('href');}};
  const reset=()=>{button.disabled=true;installer.hidden=true;installer.manifest=undefined;hideLinks();$('version').textContent='Checking release…';};
  const read=async url=>{const response=await fetch(url,{cache:'no-store'});if(!response.ok)throw Error(`Download failed (${response.status})`);return response;};
  reset();selector.disabled=true;
  if(observeDialog)observeDialog(open=>{busy=open;selector.disabled=open||!catalog;});
  async function selectBoard(boardId){
    if(busy)return;
    const token=++revision;let verified=false;
    reset();selector.value=boardId;
    try{
      const board=Object.hasOwn(BOARDS,boardId)?BOARDS[boardId]:null,entry=catalog.boards.find(item=>item.id===boardId);
      if(!board||!entry)throw Error('Unsupported board selection');
      $('target').textContent=board.description;$('compatibility').textContent=board.compatibility;$('restart').textContent=board.restart;
      button.textContent='Connect '+board.label;status.textContent='Loading '+board.label+' firmware…';
      const release=await (await read(localURL(entry.release,base))).json();
      if(token!==revision)return;
      const manifestURL=localURL(release.manifest,base);
      const manifest=await (await read(manifestURL)).json();
      if(token!==revision)return;
      const paths=validatePackage(release,manifest,base,boardId);
      if(release.version!==catalog.version)throw Error('Board release and catalog versions differ');
      $('version').textContent=release.version;
      const showDownloads=()=>{for(const [id,key] of links){$(id).href=paths[key];$(id).hidden=false;}};
      if(!secureContext){showDownloads();status.textContent='Flashing requires HTTPS. For local testing, use localhost.';return;}
      if(!('serial' in navigator)){showDownloads();status.textContent='This browser cannot flash over USB. Open this page in desktop Chrome or Edge. iOS can configure the board over Wi-Fi after installation.';return;}
      status.textContent='Verifying '+board.label+' firmware files…';
      await Promise.all(release.files.map(async file=>{
        const bytes=await (await read(localURL(file.path,base))).arrayBuffer();
        const digest=await crypto.subtle.digest('SHA-256',bytes);
        const hash=Array.from(new Uint8Array(digest),b=>b.toString(16).padStart(2,'0')).join('');
        if(bytes.byteLength!==file.size||hash!==file.sha256)throw Error('Firmware integrity check failed; installation is disabled');
      }));
      if(token!==revision)return;
      verified=true;showDownloads();toolsPromise??=loadTools();await toolsPromise;
      if(token!==revision)return;
      installer.manifest=paths.manifestURL;installer.hidden=false;button.disabled=false;
      status.textContent='Ready for '+board.label+'. Confirm the model above before connecting.';
    }catch(error){
      if(token!==revision)return;
      if(!verified)hideLinks();
      status.textContent='Installer unavailable: '+error.message+'. Reload the page or use the project’s installation instructions.';
    }
  }
  selector.onchange=()=>selectBoard(selector.value);
  try{
    catalog=validateCatalog(await (await read(new URL('boards.json',base))).json(),base);
    selector.disabled=false;
    await selectBoard(new URL(base).searchParams.get('board')||selector.value||'s3');
  }catch(error){status.textContent='Installer unavailable: '+error.message+'. Reload the page or use the project’s installation instructions.';}
  return {selectBoard};
}

if(typeof window!=='undefined'&&typeof document!=='undefined'){
  startInstaller({document,navigator,secureContext:window.isSecureContext,base:window.location.href,
    fetch:window.fetch.bind(window),crypto:window.crypto,
    observeDialog:notify=>{new MutationObserver(()=>notify(!!document.querySelector('ewt-install-dialog'))).observe(document.body,{childList:true});},
    loadTools:async()=>{await import(TOOLS_URL);await customElements.whenDefined('esp-web-install-button');}});
}
