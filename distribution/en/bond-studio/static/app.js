'use strict';
const $=id=>document.getElementById(id);
const esc=x=>String(x??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const fmt=(x,d=3)=>x==null?'—':Number(x).toFixed(d);
let project=null,activeId=null,analysis=null,union=null,version=0,history=[],saveChain=Promise.resolve(),saveTimer,toastTimer;
const viewer=new StructureViewer($('viewer'),showAtom);
const active=()=>project?.sources.find(s=>s.id===activeId);
function toast(msg){$('toast').textContent=msg;$('toast').style.display='block';clearTimeout(toastTimer);toastTimer=setTimeout(()=>$('toast').style.display='none',7000);}
async function api(path,data){const response=await fetch(path,data===undefined?{}:{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data)});const out=await response.json();if(!response.ok)throw Error(out.error||'Request failed');return out;}
function checkpoint(){if(project){history.push(JSON.stringify(project));if(history.length>20)history.shift();$('undo').disabled=false;}}
function autoSave(){clearTimeout(saveTimer);$('saveStatus').textContent='Saving…';saveTimer=setTimeout(()=>{const snapshot=JSON.parse(JSON.stringify(project));saveChain=saveChain.catch(()=>{}).then(()=>api('/api/project',snapshot)).then(()=>$('saveStatus').textContent='Saved').catch(e=>{$('saveStatus').textContent='Save failed';toast(e.message);});},250);}
function changed(){autoSave();rebuild();}
function download(name,text,type='text/plain;charset=utf-8'){const blob=new Blob([text],{type}),url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download=name;document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),3000);}
function table(headers,rows){return rows.length?'<table><thead><tr>'+headers.map(h=>'<th>'+esc(h)+'</th>').join('')+'</tr></thead><tbody>'+rows.map(row=>'<tr>'+row.map(x=>'<td>'+x+'</td>').join('')+'</tr>').join('')+'</tbody></table>':'<div class="empty-table">Add a reference to see results</div>';}
function messages(id,items,kind='warning'){$(id).innerHTML=items.map(x=>'<div class="'+kind+'">'+esc(x)+'</div>').join('');}
function enableExport(ok){$('downloadIni').disabled=!ok;$('downloadFragment').disabled=!ok;}
function renderSources(){
  $('sourceCount').textContent=project.sources.length;
  $('sources').innerHTML=project.sources.map(s=>'<div class="source '+(s.id===activeId?'active':'')+'" data-source="'+esc(s.id)+'"><input aria-label="Include in union '+esc(s.name)+'" type="checkbox" data-include="'+esc(s.id)+'" '+(s.included?'checked':'')+'><div class="source-info"><div class="source-name">'+esc(s.name)+'</div><span class="muted">'+esc(s.id)+' · '+s.structure.symbols.length+' atoms</span></div><button class="remove" title="Remove (undo available)" data-remove="'+esc(s.id)+'">×</button></div>').join('');
  document.querySelectorAll('[data-source]').forEach(el=>el.onclick=e=>{if(e.target.closest('input,button'))return;activeId=el.dataset.source;rebuild(true);});
  document.querySelectorAll('[data-include]').forEach(el=>el.onchange=()=>{checkpoint();project.sources.find(s=>s.id===el.dataset.include).included=el.checked;changed();});
  document.querySelectorAll('[data-remove]').forEach(el=>el.onclick=()=>{checkpoint();project.sources=project.sources.filter(s=>s.id!==el.dataset.remove);if(!active())activeId=project.sources[0]?.id;changed();});
}
function labelsForSource(s,a){
  const groups=new Map(),mapping=s.mappings?.[project.mode]||{};
  const labels=a.atoms.map(atom=>{const group=project.mode==='element'?atom.element:(project.mode==='coordination'?atom.element+atom.cn:atom.site);const label=mapping[group]||(project.mode==='site'?s.id+'_'+group:group);if(!groups.has(group))groups.set(group,{group,label,element:atom.element,cn:new Set(),atoms:[]});groups.get(group).cn.add(atom.cn);groups.get(group).atoms.push(atom.i);return label;});
  return {labels,groups:[...groups.values()]};
}
function renderSettings(){
  const s=active();$('noSettings').hidden=!!s;$('settings').hidden=!s;
  if(!s||!analysis)return;
  const c=s.settings;
  $('scale').value=c.scale;$('scaleNumber').value=c.scale;$('scaleLabel').textContent=fmt(c.scale,2);$('symprec').value=c.symprec;
  $('radiusTable').innerHTML=Object.entries(analysis.radii).map(([e,r])=>'<label class="setting-row"><span>'+esc(e)+'</span><input aria-label="'+esc(e)+' Radius" data-radius="'+esc(e)+'" type="number" min="0.05" max="4" step="0.01" value="'+r+'"></label>').join('');
  $('cutoffTable').innerHTML=analysis.pairs.map(p=>'<label class="setting-row"><span>'+esc(p.a+'–'+p.b)+(Object.hasOwn(c.cutoffs,p.key)?' <small class="muted">Manual</small>':'')+'</span><input aria-label="'+esc(p.key)+' Cutoff" data-cutoff="'+esc(p.key)+'" type="number" min="0" max="12" step="0.01" value="'+p.cutoff.toFixed(4)+'"></label>').join('');
  document.querySelectorAll('[data-radius]').forEach(input=>input.onchange=()=>{checkpoint();s.settings.radii[input.dataset.radius]=Number(input.value);changed();});
  document.querySelectorAll('[data-cutoff]').forEach(input=>input.onchange=()=>{checkpoint();s.settings.cutoffs[input.dataset.cutoff]=Number(input.value);changed();});
  messages('analysisWarnings',analysis.warnings);
}
function renderMapping(){
  const s=active();if(!s||!analysis){$('mappingTable').innerHTML='';return;}
  const {groups}=labelsForSource(s,analysis);
  $('mappingTable').innerHTML=table(['Current group','Element','Coordination','Atom count','Global type'],groups.map(g=>[esc(g.group),esc(g.element),[...g.cn].sort().join('/'),g.atoms.length,'<input aria-label="'+esc(g.group)+' Type label" data-map="'+esc(g.group)+'" type="text" value="'+esc(g.label)+'">']));
  document.querySelectorAll('[data-map]').forEach(input=>input.onchange=()=>{checkpoint();s.mappings??={};s.mappings[project.mode]??={};s.mappings[project.mode][input.dataset.map]=input.value.trim();changed();});
}
function renderTargets(){
  $('typeTable').innerHTML=table(['Type → element','Coordination','Reference angle / °','Target angle / °','Inequivalent count'],union.types.map(t=>[
    '<span class="dot" style="background:'+typeColor(t.label,t.element)+'"></span> <strong>'+esc(t.label)+'</strong> → '+esc(t.element)+'<div class="muted">RG2 Index '+t.eid+'</div>',
    t.cn.join('/'),fmt(t.angleStats.mean,2)+'<div class="muted">'+(t.angleStats.n?fmt(t.angleStats.min,1)+'–'+fmt(t.angleStats.max,1):'No bond angle')+'</div>',
    '<input aria-label="'+esc(t.label)+' Target angle" data-angle="'+esc(t.label)+'" type="number" min="-180" max="180" step="0.1" value="'+fmt(t.angle,3)+'">',
    '<input aria-label="'+esc(t.label)+' Inequivalent sites" data-count="'+esc(t.label)+'" type="text" value="'+esc(t.range)+'" style="width:65px">']));
  $('pairTable').innerHTML=table(['Type pair','Reference mean / Å','Range / Å','Target / Å'],union.pairs.map(p=>[
    '<strong>'+esc(p.a+'–'+p.b)+'</strong>',fmt(p.stats.mean,4),p.stats.n?fmt(p.stats.min,3)+'–'+fmt(p.stats.max,3):'Unset',
    '<input aria-label="'+esc(p.a+'-'+p.b)+' Target length" data-length="'+esc(p.key)+'" type="number" min="0.05" max="12" step="0.001" value="'+fmt(p.target,4)+'">']));
  document.querySelectorAll('[data-angle]').forEach(input=>input.onchange=()=>{checkpoint();project.targets[input.dataset.angle]??={};project.targets[input.dataset.angle].angle=Number(input.value);changed();});
  document.querySelectorAll('[data-count]').forEach(input=>input.onchange=()=>{checkpoint();project.targets[input.dataset.count]??={};project.targets[input.dataset.count].range=input.value.trim();changed();});
  document.querySelectorAll('[data-length]').forEach(input=>input.onchange=()=>{checkpoint();project.pairTargets[input.dataset.length]=Number(input.value);changed();});
}
function renderRules(){
  $('ruleCount').textContent=union.rules.length;
  $('ruleTable').innerHTML=table(['Central type','Complete neighbor environment','Coordination number','Reference atoms','Source'],union.rules.map(r=>['<strong>'+esc(r.center)+'</strong>','<span class="rules">'+esc(r.center+': '+r.neighbors.join(' '))+'</span>',r.neighbors.length,r.count,r.sources.map(s=>'<span class="source-pill">'+esc(s)+'</span>').join('')]));
}
async function rebuild(reset=false){
  const token=++version;enableExport(false);renderSources();
  document.querySelectorAll('[data-mode]').forEach(b=>b.classList.toggle('active',b.dataset.mode===project.mode));
  const explanations={coordination:'Within one element, coordination defines the type. For C3 and C4 use, for example, 120° and 109.471°; Use site classification to separate similar coordinations with different shapes.',element:'Merge sites by element and keep every observed environment. One angle target is used per element. Coordination types are suited to mixed sp²/sp³ networks.',site:'Identify sites from crystal symmetry. Labels begin separately for each reference and can be merged across references in the table.'};
  $('modeExplain').textContent=explanations[project.mode];
  $('extraRules').value=project.extraRules||'';
  for(const id of ['dimension','gid','lcpara','runlimit'])$(id).value=project.search[id];
  const s=active();$('emptyView').style.display=s?'none':'flex';$('structureName').textContent=s?s.name:'Structure preview';
  if(s)$('structureMeta').textContent='Computing periodic neighbors…';
  try{
    const result=s?await api('/api/analyze',{structure:s.structure,settings:s.settings}):null;
    if(token!==version)return;analysis=result;
    if(s){const labelData=labelsForSource(s,analysis);if(viewer.rep.reduce((a,b)=>a*b,1)*analysis.symbols.length>8000){viewer.rep=[1,1,1];['repA','repB','repC'].forEach(id=>$(id).value=1);}viewer.setData(analysis,labelData.labels,reset);$('structureMeta').textContent=analysis.formula+' · '+analysis.symbols.length+' atoms · '+analysis.spacegroup.symbol+(analysis.spacegroup.number?' / '+analysis.spacegroup.number:'')+' · '+analysis.site_count+' inequivalent sites';const labels=[...new Set(labelData.labels)];$('viewerLegend').innerHTML=labels.slice(0,18).map(label=>{const i=labelData.labels.indexOf(label);return '<span class="legend-item"><i class="dot" style="background:'+typeColor(label,analysis.symbols[i])+'"></i>'+esc(label)+'</span>';}).join('');}
    else{viewer.setData(null,[]);$('structureMeta').textContent='Import a reference structure to start';$('viewerLegend').innerHTML='';}
    showAtom(null);renderSettings();renderMapping();
    const u=await api('/api/union',project);if(token!==version)return;union=u;renderTargets();renderRules();messages('unionWarnings',u.warnings);messages('exportErrors',u.errors,'error');$('iniPreview').textContent=u.ini||'Resolve the messages above.';enableExport(!u.errors.length);$('downloadRules').disabled=!u.rules.length;
  }catch(e){if(token!==version)return;union=null;enableExport(false);messages('exportErrors',[e.message],'error');messages('unionWarnings',['Results could not be updated. '+e.message],'error');$('ruleTable').innerHTML='<div class="empty-table">Correct the settings to regenerate the rule set.</div>';$('ruleCount').textContent='—';$('iniPreview').textContent='';$('structureMeta').textContent=s?'Calculation incomplete':'Import a reference structure to start';toast(e.message);}
}
function showAtom(index){
  if(index===null||!analysis){$('atomDetail').textContent='Select an atom to see its index, type, neighbors and cell offsets.';return;}
  const a=analysis.atoms[index],labels=labelsForSource(active(),analysis).labels;
  $('atomDetail').innerHTML='<strong>#'+(index+1)+' '+esc(a.element)+' · '+esc(labels[index])+' · '+a.cn+' Coordination</strong>　Site group '+esc(a.site)+'　Mean bond angle '+fmt(a.angle.mean,2)+'°<br>'+a.neighbors.map(n=>esc(labels[n.j])+' #'+(n.j+1)+' ['+n.shift.join(',')+'] '+fmt(n.d,3)+' Å').join('; ');
}
async function addFile(name,text){
  if(project.sources.length>=100)throw Error('A project can contain at most 100 reference structures.');
  const result=await api('/api/import',{name,text});checkpoint();const id='S'+project.nextId++;
  project.sources.push({id,name,structure:result.structure,included:true,settings:{scale:1.15,symprec:.01,radii:{},cutoffs:{}},mappings:{}});activeId=id;
  autoSave();await rebuild(true);if(result.warnings.length)toast(result.warnings.join('; '));
}
async function addFiles(files){
  $('addFiles').disabled=true;
  for(const file of files){try{const bytes=await file.arrayBuffer();let text;try{text=new TextDecoder('utf-8',{fatal:true}).decode(bytes);}catch{text=new TextDecoder('gb18030').decode(bytes);}await addFile(file.name,text);}catch(e){toast(file.name+': '+e.message);}}
  $('addFiles').disabled=false;$('files').value='';
}
$('addFiles').onclick=$('emptyAdd').onclick=()=>$('files').click();$('files').onchange=e=>addFiles(e.target.files);
$('openProject').onclick=()=>$('projectFile').click();
$('projectFile').onchange=async e=>{try{const file=e.target.files[0];if(!file)return;const p=JSON.parse(await file.text());if(p.version!==1||!Array.isArray(p.sources))throw Error('Select a project JSON exported by Bond Studio.');p.targets??={};p.pairTargets??={};p.extraRules??='';p.nextId=Math.max(p.nextId||1,1+Math.max(0,...p.sources.map(s=>Number(s.id.slice(1)))));await api('/api/union',p);checkpoint();project=p;activeId=p.sources[0]?.id;changed();toast('Project opened.');}catch(e){toast(e.message);}finally{$('projectFile').value='';}};
$('saveProject').onclick=()=>download('RG2_project.json',JSON.stringify(project,null,2),'application/json;charset=utf-8');
$('newProject').onclick=()=>{checkpoint();project={version:1,mode:'coordination',sources:[],nextId:1,targets:{},pairTargets:{},extraRules:'',search:{dimension:3,gid:'1-230',lcpara:'6-16 6-16 6-16 60-120 60-120 60-120',runlimit:10000}};activeId=null;changed();};
$('undo').onclick=()=>{if(!history.length)return;project=JSON.parse(history.pop());$('undo').disabled=!history.length;if(!active())activeId=project.sources[0]?.id;changed();};
$('loadExample').onclick=async()=>{if(!$('example').value)return;try{const name=$('example').value,res=await fetch('/examples/'+encodeURIComponent(name));await addFile(name,await res.text());}catch(e){toast(e.message);}};
const drop=$('dropZone');drop.addEventListener('dragover',e=>{e.preventDefault();drop.classList.add('dragover');});drop.addEventListener('dragleave',()=>drop.classList.remove('dragover'));drop.addEventListener('drop',e=>{e.preventDefault();drop.classList.remove('dragover');addFiles(e.dataTransfer.files);});
$('resetView').onclick=()=>viewer.reset();document.querySelectorAll('[data-view]').forEach(b=>b.onclick=()=>viewer.along('abc'.indexOf(b.dataset.view)));
for(const id of ['repA','repB','repC'])$(id).onchange=()=>{const reps=['repA','repB','repC'].map(x=>Math.max(1,Math.min(6,Math.floor(Number($(x).value)||1))));if(analysis&&reps.reduce((a,b)=>a*b,1)*analysis.symbols.length>8000){toast('Limit the display to 8000 atoms. Statistics use the original cell.');['repA','repB','repC'].forEach((x,i)=>$(x).value=viewer.rep[i]);return;}viewer.rep=reps;['repA','repB','repC'].forEach((x,i)=>$(x).value=reps[i]);viewer.build();};
for(const id of ['showLabels','showGhosts','showCell'])$(id).onchange=()=>{viewer[id]=$(id).checked;if(id==='showGhosts')viewer.build();else viewer.draw();};
$('scale').oninput=()=>{$('scaleNumber').value=$('scale').value;$('scaleLabel').textContent=fmt($('scale').value,2);};
for(const id of ['scale','scaleNumber'])$(id).onchange=()=>{if(!active()||active().settings.scale===Number($(id).value))return;checkpoint();active().settings.scale=Number($(id).value);changed();};
$('symprec').onchange=()=>{if(!active()||active().settings.symprec===Number($('symprec').value))return;checkpoint();active().settings.symprec=Number($('symprec').value);changed();};
$('resetCuts').onclick=()=>{if(!active())return;checkpoint();active().settings.cutoffs={};changed();};
document.querySelectorAll('[data-mode]').forEach(b=>b.onclick=()=>{if(project.mode===b.dataset.mode)return;checkpoint();project.mode=b.dataset.mode;changed();});
$('carbonTargets').onclick=()=>{if(!union)return;checkpoint();let n=0;for(const t of union.types){if(t.element==='C'&&t.cn.length===1&&[3,4].includes(t.cn[0])){project.targets[t.label]??={};project.targets[t.label].angle=t.cn[0]===3?120:109.4712206345;n++;}}changed();toast(n?'Set the angle targets for three- and four-coordinate carbon.':'No exclusively three- or four-coordinate carbon type is present.');};
$('resetTargets').onclick=()=>{checkpoint();for(const t of Object.values(project.targets))delete t.angle;project.pairTargets={};changed();};
$('applyExtra').onclick=()=>{checkpoint();project.extraRules=$('extraRules').value;changed();};
for(const id of ['dimension','gid','lcpara','runlimit'])$(id).onchange=()=>{const next=['dimension','runlimit'].includes(id)?Number($(id).value):$(id).value.trim();if(project.search[id]===next)return;checkpoint();project.search[id]=next;if(id==='dimension'){project.search.gid=project.search.dimension===2?'1-80':'1-230';project.search.lcpara=project.search.dimension===2?'6-16 6-16 0 90 90 60-120':'6-16 6-16 6-16 60-120 60-120 60-120';}changed();};
$('downloadIni').onclick=()=>{if(union?.ini)download('para.ini',union.ini);};$('downloadFragment').onclick=()=>{if(union?.fragment)download('bond_rules.ini',union.fragment);};
$('downloadRules').onclick=()=>{if(!union)return;const rows=[['Central type','Neighbor types','Coordination number','Reference atoms','Source'],...union.rules.map(r=>[r.center,r.neighbors.join(' '),r.neighbors.length,r.count,r.sources.join(';')])];download('RG2_bond_lists.csv','\ufeff'+rows.map(row=>row.map(x=>'"'+String(x).replace(/"/g,'""')+'"').join(',')).join('\r\n'),'text/csv;charset=utf-8');};
window.addEventListener('pagehide',()=>{if(project)fetch('/api/project',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(project),keepalive:true}).catch(()=>{});});
(async()=>{try{const data=await api('/api/project');project=data.project;project.targets??={};project.pairTargets??={};project.sources.forEach(s=>{s.settings??={scale:1.15,symprec:.01,radii:{},cutoffs:{}};s.mappings??={};});activeId=project.sources[0]?.id;$('saveStatus').textContent=project.sources.length?'Restored previous project':'Autosave enabled';$('example').innerHTML='<option value="">Choose an example…</option>'+data.examples.map(e=>'<option value="'+esc(e.name)+'">'+esc(e.title)+'</option>').join('');await rebuild(true);}catch(e){toast(e.message);$('saveStatus').textContent='Could not open project';}})();
