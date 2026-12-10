const TOOLS_URL='https://unpkg.com/esp-web-tools@10.1.1/dist/web/install-button.js?module';
const EXPECTED=[['bootloader.bin',0],['partitions.bin',0x8000],['boot_app0.bin',0xe000],['firmware.bin',0x10000]];
const PROTECTED=[[0x9000,0xe000],[0x290000,0x2b0000]];

export function validatePackage(release,manifest,base){
  if(release.chipFamily!=='ESP32-S3'||release.flashSizeMB!==4||typeof release.version!=='string')throw Error('Unsupported firmware release');
  const root=new URL('./',base);
  const local=path=>{
    if(typeof path!=='string'||!path||path.includes('\\'))throw Error('Invalid firmware path');
    const url=new URL(path,root);
    if(url.origin!==root.origin||!url.pathname.startsWith(root.pathname))throw Error('Firmware must be hosted with this installer');
    return url;
  };
  const manifestURL=local(release.manifest);
  local(release.download);local(release.checksums);
  if(manifest.version!==release.version||manifest.new_install_prompt_erase!==true||manifest.new_install_improv_wait_time!==0)throw Error('Invalid install options');
  if(manifest.builds?.length!==1||manifest.builds[0].chipFamily!=='ESP32-S3')throw Error('Incorrect firmware target');
  const parts=manifest.builds[0].parts;
  if(parts?.length!==4||release.files?.length!==4)throw Error('Incomplete firmware package');
  let end=0;
  for(let i=0;i<EXPECTED.length;i++){
    const [name,offset]=EXPECTED[i],part=parts[i],file=release.files[i];
    if(part.path!==name||part.offset!==offset||file.offset!==offset||!Number.isInteger(file.size)||file.size<=0||!/^[a-f0-9]{64}$/.test(file.sha256))throw Error('Invalid firmware section');
    if(local(file.path).href!==new URL(part.path,manifestURL).href)throw Error('Manifest and firmware paths differ');
    const high=offset+Math.ceil(file.size/4096)*4096;
    if(offset<end||high>0x400000||PROTECTED.some(([low,top])=>offset<top&&high>low))throw Error('Firmware overlaps configuration storage');
    end=high;
  }
  return {manifestURL:manifestURL.href,download:local(release.download).href,checksums:local(release.checksums).href};
}

export async function startInstaller({document,navigator,secureContext,base,fetch,crypto,loadTools}){
  const status=document.getElementById('status'),button=document.getElementById('connect'),installer=document.getElementById('installer');
  button.disabled=true;installer.hidden=true;
  try{
    const read=async url=>{const response=await fetch(url,{cache:'no-store'});if(!response.ok)throw Error(`Download failed (${response.status})`);return response};
    const release=await (await read(new URL('release.json',base))).json();
    // Validate the manifest URL before requesting it.
    const root=new URL('./',base),manifestURL=new URL(release.manifest,root);
    if(manifestURL.origin!==root.origin||!manifestURL.pathname.startsWith(root.pathname))throw Error('Invalid manifest location');
    const manifest=await (await read(manifestURL)).json();
    const paths=validatePackage(release,manifest,base);
    document.getElementById('version').textContent=release.version;
    for(const [id,href] of [['download',paths.download],['checksums',paths.checksums]]){const a=document.getElementById(id);a.href=href;a.hidden=false;}
    if(!secureContext){status.textContent='Flashing requires HTTPS. For local testing, use localhost.';return;}
    if(!('serial' in navigator)){status.textContent='This browser cannot flash over USB. Open this page in desktop Chrome or Edge. iOS can configure the board over Wi-Fi after installation.';return;}
    status.textContent='Verifying firmware files…';
    await Promise.all(release.files.map(async file=>{
      const bytes=await (await read(new URL(file.path,base))).arrayBuffer();
      const digest=await crypto.subtle.digest('SHA-256',bytes);
      const hash=Array.from(new Uint8Array(digest),b=>b.toString(16).padStart(2,'0')).join('');
      if(bytes.byteLength!==file.size||hash!==file.sha256)throw Error('Firmware integrity check failed; installation is disabled');
    }));
    await loadTools();
    // ESP Web Tools requests USB access only when the visitor clicks Connect.
    installer.manifest=paths.manifestURL;installer.hidden=false;button.disabled=false;
    status.textContent='Ready. Choose Connect device to select your ESP32-S3.';
  }catch(error){
    status.textContent='Installer unavailable: '+error.message+'. Reload the page or use the project’s installation instructions.';
  }
}

if(typeof window!=='undefined'&&typeof document!=='undefined'){
  startInstaller({document,navigator,secureContext:window.isSecureContext,base:window.location.href,
    fetch:window.fetch.bind(window),crypto:window.crypto,
    loadTools:async()=>{await import(TOOLS_URL);await customElements.whenDefined('esp-web-install-button');}});
}
