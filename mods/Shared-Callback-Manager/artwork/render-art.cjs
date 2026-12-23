// Developer-only renderer for original Shared Callback Manager SVG artwork.
// Requires the already installed Node + sharp runtime. No dependency installation.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const sharp = require(process.env.SCM_SHARP_MODULE || 'sharp');
const root=__dirname;
function pin(p) { const b=fs.readFileSync(p); return {file:path.basename(p),bytes:b.length,sha256:crypto.createHash('sha256').update(b).digest('hex')}; }
function ownedBytes() { return fs.readdirSync(root,{withFileTypes:true}).filter(v=>v.isFile()).reduce((n,v)=>n+fs.statSync(path.join(root,v.name)).size,0); }
async function main() {
 const start=process.hrtime.bigint();
 const initial=ownedBytes();
 if(initial+8388608>16777216) throw Error('Artwork bound');
 const sizes=[['icon',512,512],['hero',1280,720]];
 const exported=[];
 for(const [name,w,h] of sizes) {
  const dest=path.join(root,name+'.png'); if(fs.existsSync(dest)) throw Error('Refuse overwrite '+dest);
  const info=await sharp(path.join(root,name+'.svg'),{limitInputPixels:2000000}).png({compressionLevel:9}).toFile(dest);
  const meta=await sharp(dest).metadata();
  if(meta.width!==w||meta.height!==h||meta.format!=='png') throw Error('Wrong dimensions/format');
  exported.push({...pin(dest),width:w,height:h,format:meta.format,hasAlpha:meta.hasAlpha});
 }
 for(const n of [32,64]) {
  const dest=path.join(root,'icon-'+n+'.png'); if(fs.existsSync(dest)) throw Error('Refuse overwrite');
  await sharp(path.join(root,'icon.svg')).resize(n,n).png({compressionLevel:9}).toFile(dest);
  exported.push({...pin(dest),width:n,height:n,role:'inspection derivative'});
 }
 const preview=path.join(root,'icon-size-review.png'); if(fs.existsSync(preview)) throw Error('Refuse overwrite');
 const label=Buffer.from('<svg width="400" height="128" xmlns="http://www.w3.org/2000/svg"><rect width="400" height="128" fill="#E7E3DA"/><g font-family="Arial, sans-serif" font-size="14" fill="#12212B"><text x="24" y="24">32 px</text><text x="144" y="24">64 px</text></g></svg>');
 await sharp(label).composite([{input:fs.readFileSync(path.join(root,'icon-32.png')),left:24,top:48},{input:fs.readFileSync(path.join(root,'icon-64.png')),left:144,top:40}]).png().toFile(preview);
 exported.push({...pin(preview),width:400,height:128,role:'inspection contact sheet'});
 const record={id:'HD2-RELEASE-PREP-001/SCM-ART-r01',created_UTC:new Date().toISOString(),state:'EXPORTED_PENDING_VISUAL_READBACK',renderer:{node:process.version,sharp:sharp.versions,command:['node','render-art.cjs'],exit_code:0},sources:['icon.svg','hero.svg'].map(n=>pin(path.join(root,n))),exports:exported,rights:{authorship:'Original code-native vector geometry and composition authored for this project with AI assistance; no third-party logo, photo, icon or source image used.',licence:'MIT, see LICENSE.',fonts:'SVG requests system Arial/Helvetica/sans-serif. No font binary is copied, embedded or distributed. Raster text is rendered by the installed SVG stack; exact family selected by the system font fallback is not asserted.'},claim_limits:['Artwork illustrates one-to-many callback routing and is not runtime evidence.','Version label0.1.0 identifies the depicted release; artwork is not runtime evidence or distribution approval.','Editable SVG text appearance may vary with available system fonts.'],resources:{initial_logical_bytes:initial,final_logical_bytes:ownedBytes(),retained_cap:8388608,transient_cap:16777216,instantaneous_peak:'UNKNOWN; file-based sampling only',render_elapsed_seconds:Number(process.hrtime.bigint()-start)/1e9}};
 fs.writeFileSync(path.join(root,'artwork-manifest-r01.json'),JSON.stringify(record,null,2)+'\n');
 if(ownedBytes()>8388608) throw Error('Retained artwork cap exceeded');
 console.log(JSON.stringify(record,null,2));
}
main().catch(e=>{console.error(e.stack||String(e)); process.exitCode=1;});
