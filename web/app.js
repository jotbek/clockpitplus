'use strict';
// Clockpit's local SVG icons.
const $=id=>document.getElementById(id);
const all=selector=>Array.from(document.querySelectorAll(selector));
const paths={
  weather:'M9 19h9a4 4 0 1 0-1.6-7.7A5.2 5.2 0 1 0 9 19ZM3.5 12a5.5 5.5 0 0 1 10-4.5M7 2v1M1 7l1 .5M2.5 3.5l.8 .8',
  calendar:'M5 5h14q2 0 2 2v13H3V7q0-2 2-2ZM7 3v4m10-4v4M3 10h18M7 14h2m3 0h2m3 0h.1M7 17h2m3 0h2',
  dragonfly:'M12 6v15M10 4a2 2 0 1 1 4 0 2 2 0 1 1-4 0ZM12 10C1-1 0 7 3 9q2 1 9 1C23-1 24 7 21 9q-2 1-9 1Zm0 1C1 11 2 17 6 16q3-1 6-5 3 4 6 5c4 1 5-5-6-5Z',
  frog:'M4 10Q1 3 7 3q3 0 4 3h2q1-3 4-3 6 0 3 7 6 10-8 10T4 10ZM7 7h.2M17 7h.2M7 13q5 5 10 0',
  fry:'M7 7q7-8 14 0-7 8-14 0Zm0 0L3 4v6ZM17 7h.2M17 17q-7-8-14 0 7 8 14 0Zm0 0 4-3v6ZM7 17h.2',
  firefly:'M12 3a9 9 0 1 0 9 12Q8 18 12 3ZM18 3l1 3 3 1-3 1-1 3-1-3-3-1 3-1Z',
  atlas:'M2 5l7-3 6 3 7-3v17l-7 3-6-3-7 3Zm7-3v17m6-14v17',
  summit:'M2 20 10 5l4 7 3-5 5 13ZM7 11l3 2 2-3',
  spin:'M4 16q-5-7 7-10 10-2 11 4t-14 8l3-3m-3 3 2 4M14 11a2 2 0 1 1-4 0 2 2 0 1 1 4 0',
  pin:'M12 22S4 14 4 9a8 8 0 1 1 16 0c0 5-8 13-8 13ZM15 9a3 3 0 1 1-6 0 3 3 0 1 1 6 0Z',
  shell:'M2 14q10 3 20 0l-5 6H7ZM2 14Q4 1 12 3q8-2 10 11M7 6l1 3m9-3-1 3M12 3v3m-3 6a3 3 0 1 0 6 0 3 3 0 1 0-6 0Z',
  fish:'M6 14q9-10 16 0-7 10-16 0Zm0 0-4-4v8ZM16 13h.5M10 5h.3M15 2h.3M4 3l2 2',
  jelly:'M4 12V9a8 7 0 0 1 16 0v3q-2 3-4 0-2 3-4 0-2 3-4 0-2 3-4 0ZM8 8q1-2 3-2M6 16q2 2 0 4m4-4q-2 3 0 6m4-6q2 3 0 6m4-6q-2 2 0 4',
  turtle:'M2 14q0-9 8-9 7 0 8 9Z M17 11q3-5 5-1 1 4-4 4M6 14l-2 4h3l3-4m2 0 3 4h3l-2-4M7 6l2 4h3l2-4M9 10l-2 4m5-4 2 4',
  video:'M3 8a3 3 0 0 1 3-3h12a3 3 0 0 1 3 3v8a3 3 0 0 1-3 3H6a3 3 0 0 1-3-3Zm7 1 5 3-5 3Z',
  external:'M14 4h6v6m0-6L10 14m0-9H5v14h14v-5',
  thermo:'M14 13.5V5a3 3 0 0 0-6 0v8.5a5 5 0 1 0 6 0ZM11 9v8m0-1.5a1.5 1.5 0 1 0 0 3 1.5 1.5 0 1 0 0-3ZM17 5h3m-3 4h2',
  wifi:'M2 8a16 16 0 0 1 20 0M5 11.5a11 11 0 0 1 14 0M8 15a6.5 6.5 0 0 1 8 0M12 18a1 1 0 1 1 0 2 1 1 0 1 1 0-2Z',
  chevron:'m9 6 6 6-6 6',
  search:'M18 10.5a7.5 7.5 0 1 1-15 0 7.5 7.5 0 0 1 15 0ZM16 16l5 5',
  enter:'M20 5v10H4m6-6-6 6 6 6',
  check:'m5 12 4 4L19 6',
  bolt:'M14 2 4 14h7l-1 8 10-13h-7z',
  flight:'M2 12a10 10 0 1 0 20 0 10 10 0 1 0-20 0ZM6 12a6 6 0 1 0 12 0 6 6 0 1 0-12 0Zm4 0a2 2 0 1 0 4 0 2 2 0 1 0-4 0Z',
  download:'M4 16v5h16v-5M12 3v13M6 10l6 6 6-6',
  wand:'m3 18 11-11 3 3L6 21zM11 10l3 3M5 3v6M2 6h6M19 14v6m-3-3h6M19 2v4m-2-2h4',
  cube:'M12 2 2.5 7v10l9.5 5 9.5-5V7zM2.5 7l9.5 5 9.5-5M12 12v10',
  rotate:'M4 4v6h6M4 10a8.5 8.5 0 1 1 1 7',
  undo:'M3 9h11a6 6 0 0 1 0 12h-2M9 3 3 9l6 6',
  redo:'M21 9H10a6 6 0 0 0 0 12h2M15 3l6 6-6 6',
  duplicate:'M8 8h13v13H8zM4 16H3V3h13v2m-5 9.5h7m-3.5-3.5v7',
  type:'M4 7V4h16v3M12 4v16m-4 0h8',
  image:'M3 3h18v18H3zM3 17l5-5 4 4 4-5 5 6M10 8a1.5 1.5 0 1 1-3 0 1.5 1.5 0 1 1 3 0',
  pen:'M4 16 17 3q1-1 2 0l2 2q1 1 0 2L8 20l-5 1ZM14 6l4 4',
  erase:'M3 13 14 2l8 8-11 11H9l-6-6q-1-1 0-2Zm4-4 8 8M9 21h12',
  bucket:'m3 11 8-8 9 9-9 9H9l-7-7zM2 12h18M5 2l7 7m9 7q-4 5 0 5t0-5Z',
  mirror:'M12 2v4m0 4v4m0 4v4M8 5 2 17h6zM16 5l6 12h-6z',
  drop:'M12 2c-2 5-7 9-7 13a7 7 0 0 0 14 0c0-4-5-8-7-13Z',
  save:'M4 3h13l4 4v14H3V3zM8 3v6h8V3M7 21v-8h10v8',
  send:'M3 4l19 8-19 8 3-8Zm3 8h16',
  stop:'M5 5h14v14H5z',
  leaf:'M20 3C14 6 9 3 5 8a7 7 0 0 0 10 10Q21 14 20 3ZM3 21l11-11',
  scenes:'M3 5h12v14H3z M7 2h11v14m3-11v8M6 9h6m-6 4h3',close:'M5 5l14 14m0-14L5 19',trash:'M3 6h18M9 6V3h6v3m-9 0 1 15h10l1-15m-8 4v7m4-7v7',
  grid:'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',
  folder:'M2 7V5a1 1 0 0 1 1-1h6l2 3h10a1 1 0 0 1 1 1v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V7zm0 3h20',
  cpu:'M5 5h14v14H5z M9 9h6v6H9z M9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3',
  globe:'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M2 12h20M12 2q-9 10 0 20 9-10 0-20',
  moon:'M20.9 13A9 9 0 1 1 11 3a7 7 0 0 0 9.9 10Z',
  sun:'M16 12a4 4 0 1 1-8 0 4 4 0 1 1 8 0M12 1.8v2.4m0 15.6v2.4M1.8 12h2.4m15.6 0h2.4M5 5l1.5 1.5m11 11L19 19M5 19l1.5-1.5m11-11L19 5',
  logout:'M10 4H4v16h6M9 12h12m-5-5 5 5-5 5',
  clock:'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M12 6v6l4 2',
  eye:'M2 12q10-15 20 0-10 15-20 0zM15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0',
  blind:'M2 2l20 20M9 5q8-2 13 7l-3 4m-3 2q-8 4-14-6l4-5m3 3q-1 6 5 5',
  camera:'M3 6h4l2-3h6l2 3h4q1 0 1 2v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V8q0-2 1-2zM16 13a4 4 0 1 1-8 0 4 4 0 1 1 8 0',
  expand:'M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6',
  shrink:'M9 3v6H3m12-6v6h6M3 15h6v6m12-6h-6v6',
  previous:'M6 5v14m13-14L9 12l10 7z',next:'M18 5v14M5 5l10 7-10 7z',
  pause:'M6.5 5h3v14h-3zM14.5 5h3v14h-3z',play:'M7 4.5v15L19 12z',
  star:'m12 2 3.1 6.6 7.1 1-5.2 5 1.3 7-6.3-3.4-6.3 3.4 1.3-7-5.2-5 7.1-1Z',
  shuffle:'M3 6h3q3 0 6 6t6 6h3M3 18h3q2 0 3.5-2.5m5-7Q16 6 18 6h3M18 3l3 3-3 3m0 6 3 3-3 3',
  layers:'M12 3 2 8l10 5 10-5zM2 12l10 5 10-5M2 16l10 5 10-5',
  sliders:'M3 7h3m4 0h11M3 17h11m4 0h3M10 7a2 2 0 1 1-4 0 2 2 0 1 1 4 0m8 10a2 2 0 1 1-4 0 2 2 0 1 1 4 0',
  plus:'M4 12h16m-8-8v16',minus:'M4 12h16',
  activity:'M2 12h5l3-9 4 18 3-9h5',timer:'M21 14a9 9 0 1 1-18 0 9 9 0 1 1 18 0M9 2h6m-3 0v3m7 2 2-2m-9 9 3-4',
  memory:'M3 5h18v13H3zM7 9v4m5-4v4m5-4v4M6 18v2m4-2v2m4-2v2m4-2v2',
  power:'M12 2v10M6 5a9 9 0 1 0 12 0',matrix:'M4 4h1m6 0h1m6 0h1M4 12h1m6 0h1m6 0h1M4 20h1m6 0h1m6 0h1',
  lock:'M5 10h14v11H5zM8 10V7a4 4 0 1 1 8 0v3m-4 5v2',arrow:'M3 12h18m-6-6 6 6-6 6',
  upload:'M4 16v5h16v-5M12 3v13M6 9l6-6 6 6',refresh:'M21 10A9 9 0 0 0 4 8L3 9m0-5v5h5m-5 5a9 9 0 0 0 17 2l1-1m0 5v-5h-5',
  tools:'M21 4l-5 5-2-2 5-5Q9 1 11 10L3 18q-2 3 2 4l9-9q9 2 7-9Z',
  shield:'M12 2 3 6v6q0 6 9 10 9-4 9-10V6zM8 12l3 3 5-6'
};
function icon(el,name){
  if(el.dataset.drawn===name)return;
  el.dataset.drawn=name;
  const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
  const path=document.createElementNS(svg.namespaceURI,'path');
  svg.setAttribute('viewBox','0 0 24 24');
  svg.setAttribute('aria-hidden','true');
  path.setAttribute('d',paths[name]);
  svg.append(path);
  el.replaceChildren(svg);
}
function label(el,text){
  if(el.title===text)return;
  el.title=text;
  el.setAttribute('aria-label',text);
}
function put(id,value){
  const el=$(id);
  if(el.textContent!==String(value))el.textContent=value;
}
const el=(tag,text,cls)=>{
  const e=document.createElement(tag);
  if(text!=null)e.textContent=text;
  if(cls)e.className=cls;
  return e;
};
function symbol(name) {
  const i=el('i');
  icon(i,name);
  return i;
}
function button(text,run,cls='subtle',name) {
  const b=el('button',text,cls);
  if(name)b.prepend(symbol(name));
  b.onclick=run;
  return b;
}
function tool(name,title,run) {
  const b=button(null,run,'iconBtn',name);
  label(b,title);
  return b;
}
function canvas(size=64) {
  const c=el('canvas');
  c.width=c.height=size;
  return c;
}
function pressed(node,value) {node.setAttribute('aria-pressed',String(!!value))}
function download(data,name,type) {
  const a=el('a');
  a.href=URL.createObjectURL(data instanceof Blob?data:new Blob([data],{type}));
  a.download=name;
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(()=>URL.revokeObjectURL(a.href),30000);
}
function get(key,fallback) {
  try{return JSON.parse(localStorage.getItem('cp+.'+key))??fallback}catch{return fallback}
}
function save(key,value) {
  try{localStorage.setItem('cp+.'+key,JSON.stringify(value));return true}
  catch{toast(tr('Brak miejsca w przeglądarce','Browser storage unavailable'));return false}
}
// Start in English on existing installations as well as new browsers.
let language=get('locale','en')==='pl'?'pl':'en';
const tr=(pl,en)=>language==='en'?en:pl;
function num(value,precision=1) {
  return Number.isFinite(value)?Number(value.toFixed(precision)).toLocaleString(language,{maximumFractionDigits:precision}):'—';
}
function duration(sec) {
  if(!Number.isFinite(sec))return '—';
  const d=Math.floor(sec/86400),h=Math.floor(sec/3600)%24,m=Math.floor(sec/60)%60,s=Math.floor(sec)%60;
  return [(d?d+' d':''),(h?h+' h':''),(m?m+' min':''),(!d&&!h&&s?s+' s':'')].filter(Boolean).join(' ')||'0 s';
}
function slider(input) {
  input.style.setProperty('--pos',(input.value-input.min)*100/(input.max-input.min)+'%');
}
function modal(title,...children) {
  put('modalHeading',title);
  $('content').replaceChildren(...children);
  if(!$('modal').open)$('modal').showModal();
}
const closeModal=()=>$('modal').close();
$('close').onclick=closeModal;
$('modal').onclick=e=>{if(e.target===$('modal')) {
  const b=e.target.getBoundingClientRect();
  if(e.clientX<b.left||e.clientX>b.right||e.clientY<b.top||e.clientY>b.bottom)closeModal();
}};
function nameDialog(title,value,accept) {
  const input=el('input');
  input.maxLength=32;
  input.value=value;
  label(input,tr('Nazwa','Name'));
  const ok=button(tr('Zapisz','Save'),()=>{
    if(!input.value.trim())return input.focus();
    if(accept(input.value.trim())!==false)closeModal();
  },'primary','save');
  input.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();ok.click()}};
  modal(title,input,ok);
  input.select();
}
let toastTimer;
function toast(message) {
  clearTimeout(toastTimer);
  put('toast',message);
  $('toast').hidden=false;
  toastTimer=setTimeout(()=>$('toast').hidden=true,3400);
}

let state=null,online=false,connecting=true,page='home',filter='all',visible=true;
let favorites=new Set(get('stars',[])),scenes=get('scenes',[]);
let activeChart=null,preview=get('preview',navigator.connection?.saveData?'lite':'live'),depth=get('depth',false);
let frame=null,frameTime=0,frameRequests=0,previewRate=null;
const small=matchMedia('(max-width:820px)');
const modules=()=>state?.modules||[];
const byId=id=>modules().find(item=>item.id===id);
const current=()=>byId(state?.id);
const nameOf=item=>item?.[language]||item?.id||'—';
const pct=value=>Math.round(value*100/255)+'%';
const brightnessMax=()=>state?.brightness_max===510?510:255;
const showActive=()=>state?.studio_remaining>0;
const playingName=()=>state?.game?.active?state.game.title:!showActive()?nameOf(current()):!state.studio_fps?'Pixel Studio':
  state.studio_frames===1?tr('Zdjęcie','Photo'):tr('Film','Video loop');
const switchAvailable=()=>state?.classic_url==='/';

function translate() {
  document.documentElement.lang=language;
  $('lang').value=language;
  put('language',tr('EN','PL'));
  label($('language'),tr('English','Polski'));
  for(const node of all('[data-pl]')) {
    node.dataset.en??=node.textContent;
    node.textContent=node.dataset[language];
  }
  for(const node of all('[data-label]'))label(node,tr(...node.dataset.label.split('|')));
  setupMetrics();
  gallery();
  sync();
  workshop.localize();
}
function chooseLanguage(next) {
  language=next;
  save('locale',language);
  translate();
}
$('lang').onchange=e=>chooseLanguage(e.target.value);
$('language').onclick=()=>chooseLanguage(tr('en','pl'));
function theme(next) {
  $('theme').value=next;
  document.documentElement.classList.toggle('light',next==='light');
  document.querySelector('meta[name=theme-color]').content=next==='light'?'#f4f5f8':'#0e1014';
}
$('theme').onchange=e=>{theme(e.target.value);save('theme',e.target.value)};
function nav() {
  const tab=page==='home'&&!visible&&small.matches?'gallery':page;
  for(const node of all('nav button')) {
    if(node.dataset.go===tab)node.setAttribute('aria-current','page');
    else node.removeAttribute('aria-current');
  }
  $('mini').hidden=page!=='home'||visible||!small.matches||document.body.classList.contains('expanded');
}
function go(next) {
  const isGallery=next==='gallery';
  page=isGallery?'home':next;
  for(const node of all('main>section'))node.hidden=node.id!==page;
  expand(false);
  if(page!=='studio')workshop.stop();
  if(page==='telemetry')renderStats();
  if(isGallery)$('gallery').scrollIntoView();
  else window.scrollTo(0,0);
  nav();
  nextFrame(0);
}
for(const node of all('[data-go]'))node.onclick=()=>go(node.dataset.go);
for(const node of all('[data-click]'))node.onclick=()=>$(node.dataset.click).click();
small.addEventListener('change',nav);
new IntersectionObserver(entries=>{
  // The stage may have hidden and reappeared before a single delivery.
  visible=entries[entries.length-1].isIntersecting;
  nav();
  nextFrame(0);
}).observe($('stage'));

// Serialize device writes. An older status poll may never overwrite a later user action.
let pollTimer,sequence=0,waiting=0,queue=Promise.resolve(),lastStatus=0;
async function request(path,data,binary=false,signal=null) {
  const controller=new AbortController();
  const cancel=()=>controller.abort();
  if(signal?.aborted)cancel();
  signal?.addEventListener('abort',cancel,{once:true});
  const timeout=setTimeout(()=>controller.abort(),data?10000:5000);
  try{
    const options={cache:'no-store',signal:controller.signal,credentials:'same-origin'};
    if(data){
      const raw=data instanceof Uint8Array;
      Object.assign(options,{method:'POST',headers:{'Content-Type':raw?'application/octet-stream':'application/json'},
        body:raw?data:JSON.stringify(data)});
    }
    const response=await fetch('api/'+path,options);
    if(response.status===401){location.reload();throw new Error('401')}
    if(!response.ok) {
      const problem=await response.json().catch(()=>({}));
      throw new Error(problem.error||tr('Błąd urządzenia ','Device error ')+response.status);
    }
    if(path==='logout')return;
    if(binary) {
      const bytes=new Uint8Array(await response.arrayBuffer());
      if(path.startsWith('preview?')){
        const cursor=response.headers.get('X-Preview-Sequence');
        if(!/^\d{1,20}$/.test(cursor||'')||bytes.length%12288||bytes.length>8*12288)
          throw new Error('Invalid preview batch');
        return {bytes,cursor,reset:response.headers.get('X-Preview-Reset')==='1'};
      }
      if(bytes.length!==12288)throw new Error(tr('Brak obrazu','Frame unavailable'));
      if(path==='clock-preview') {
        const bounds=(response.headers.get('X-Clock-Bounds')||'').split(',').map(Number);
        if(bounds.length!==4||!bounds.every(n=>Number.isInteger(n)&&n>=0&&n<=64))
          throw new Error(tr('Brak podglądu zegara','Clock preview unavailable'));
        return {bytes,bounds};
      }
      return bytes;
    }
    return await response.json();
  }finally{clearTimeout(timeout);signal?.removeEventListener('abort',cancel)}
}
function scheduleState(delay=1500) {
  clearTimeout(pollTimer);
  if(!document.hidden&&!$('gamePad').open&&!$('atlasPanel').open)pollTimer=setTimeout(poll,delay);
}
async function poll() {
  if(waiting||document.hidden||$('atlasPanel').open)return;
  const start=++sequence;
  try {
    const s=await request('state');
    if(start===sequence)receive(s,true);
  }catch(e) {
    if(start===sequence) {
      connecting=false;
      online=false;
      cancelFrames();
      sync();
      console.warn('Clockpit+',e.message);
    }
  }finally{if(start===sequence)scheduleState(online?1500:3500)}
}
function send(data,path='set') {
  ++sequence;
  ++waiting;
  const work=async()=>{
    try {
      const result=await request(path,data);
      receive(result,false);
      return true;
    }catch(error) {
      toast(error.name==='AbortError'||error.name==='TypeError'?tr('Nie udało się połączyć z urządzeniem','Connection failed'):error.message);
      sync();
      return false;
    }finally{
      if(!--waiting){sync();scheduleState(350)}
    }
  };
  return queue=queue.then(work,work);
}
function receive(s,record) {
  const rebuild=!state||JSON.stringify(s.modules)!==JSON.stringify(state.modules);
  const refresh=!online||state?.id!==s.id||state?.power!==s.power||state?.paused!==s.paused||
    Boolean(state?.brightness)!==Boolean(s.brightness)||
    state?.rotation!==s.rotation||state?.overlay!==s.overlay||showActive()!==(s.studio_remaining>0);
  state=s;
  connecting=false;
  online=true;
  lastStatus=performance.now();
  if(rebuild)gallery();
  if(record)sample();
  sync();
  if(refresh)nextFrame(0);
}
$('retry').onclick=()=>scheduleState(0);
$('logout').onclick=async()=>{
  try{await request('logout',{});location.reload()}
  catch{toast(tr('Nie udało się wylogować','Could not sign out'))}
};
function tick() {
  const elapsed=online?Math.floor((performance.now()-lastStatus)/1000):0;
  let time=state?.stats?.time||'—';
  if(online&&/^\d\d:\d\d:\d\d$/.test(time)){
    const [h,m,s]=time.split(':').map(Number);
    time=new Date(1000*(h*3600+m*60+s+elapsed)).toISOString().slice(11,19);
  }
  put('deviceTime',time);
  if(state && online)syncTimer();
  if(showActive())put('remaining',duration(Math.max(0,Math.ceil(state.studio_remaining-elapsed))));
}
function syncEffect(){
  const module=current(),effect=module?.effect,node=$('effect'),bar=$('effectTime');
  node.hidden=!module?.action||showActive()||!!state?.game?.active;
  node.disabled=!online||state.paused||!state.power||!state.brightness||!!state.atlas?.live;
  let active=node;
  for(const [group,id,event] of [[$('reefVisits'),'clockwork',state.aquarium_event],[$('pondVisits'),'koi',state.pond_event]]){
    group.hidden=node.hidden||state.id!==id;
    for(const visit of group.children){
      visit.disabled=node.disabled;
      if(!group.hidden&&visit.dataset.visit===event)active=visit;
    }
  }
  if(bar.parentElement!==active)active.append(bar);
  for(const a of bar.getAnimations?.()||[])a.cancel();
  if(node.hidden)return;
  const name=effect?.[language]||module.action;
  const remaining=Math.max(0,state.effect_remaining_ms||0);
  node.querySelector('span').textContent=name;
  label(node,name+(active===node&&remaining&&!node.disabled?tr(' · Powtórz',' · Replay'):''));
  bar.hidden=!remaining||!effect;
  if(bar.hidden)return;
  const fraction=Math.min(1,remaining/effect.ms);
  bar.style.transform='scaleX('+fraction+')';
  if(bar.animate && !state.paused && state.power && online && !matchMedia('(prefers-reduced-motion: reduce)').matches)
    bar.animate([{transform:'scaleX('+fraction+')'},{transform:'scaleX(0)'}],
      {duration:remaining/state.speed,fill:'forwards'});
}
function sync() {
  for(const node of all('[data-device]'))node.disabled=!online;
  $('atlasEntry').hidden=state?.id!=='aurora'||showActive()||!!state?.game?.active;
  $('atlasLaunch').disabled=!online||!!state?.atlas?.live;
  $('atlasResume').hidden=!state?.atlas?.pinned||!!state?.atlas?.live;
  $('gameLaunch').hidden=!state?.game?.title;
  if(state?.game?.title){
    const active=state.game.active;
    $('gameLaunch').disabled=!online||active;
    put('gameLaunchText',active?state.game.title:tr('Zagraj w ','Play ')+state.game.title);
    put('gameLaunchNote',active?tr('Gra w toku','In use'):tr('Pad i dźwięk','Pad & audio'));
  }
  mediaStudio.sync();
  $('connection').classList.toggle('online',online);
  put('connected',online?'Online':connecting?tr('Łączenie…','Connecting…'):'Offline');
  $('lost').hidden=online||connecting;
  $('panelFault').hidden=!online||state?.stats?.panel_fault!==true;
  $('panelWaiting').hidden=!online||state?.stats?.panel_waiting!==true;
  put('lostMessage',tr('Brak połączenia z matrycą. Ponawiam próbę…','Disconnected from the display. Retrying…'));
  $('devices').hidden=!switchAvailable();
  if(switchAvailable())$('classic').href=state.classic_url;
  $('logout').hidden=!state||state.proxy||state.stats?.driver==='Simulator';
  put('origin',location.origin+location.pathname+(state?.proxy?tr(' · Dostęp przez serwer proxy',' · Authenticated proxy'):''));
  $('saveScene').disabled=$('addScene').disabled=$('playlist').disabled=$('backup').disabled=$('restore').disabled=!online;
  $('star').disabled=!state;
  $('exportStats').disabled=!samples.length;
  tick();
  if(!state){screen();return}
  const playing=playingName();
  put('now',playing);
  document.title=playing+' · Clockpit+';
  document.querySelector('#mini span').textContent=playing;
  syncEffect();
  pressed($('power'),state.power);
  pressed($('overlay'),state.overlay);
  const solo=state.id==='clock';
  $('overlay').hidden=solo;
  $('currentFace').hidden=!solo;
  const face=state.clock?.face||'horizon';
  $('currentFace').querySelector('span').textContent=face[0].toUpperCase()+face.slice(1);
  $('editClock').querySelector('span').textContent=solo?tr('Tarcza zegara','Clock face'):tr('Styl zegara','Clock style');
  const badge=state.details?.weather;
  const showWeather=badge?.[solo?'face':'enabled'];
  const showDate=state.details?.date?.[solo?'face':'enabled'];
  const weather=state.weather;
  let labelText=showDate?tr('Data','Date'):tr('Ustaw','Set up');
  if(showWeather){
    labelText=!weather?.name?tr('Wybierz miasto','Choose a city'):
      weather.status==='unavailable'?tr('Brak danych','Unavailable'):
      weather.status==='loading'?tr('Pobieranie…','Updating…'):
      weather.name==='My location'?tr('Moja lokalizacja','My location'):weather.name;
    if(weather?.current){
      const temp=weather.current.temperature_2m;
      const far=state.details.units==='F';
      const value=far?temp*1.8+32:temp;
      const n=Math.sign(value)*Math.round(Math.abs(value));
      labelText=(weather.status==='stale'?'~':'')+n+'°'+(far?'F':'C')+' · '+labelText;
    }
  }
  put('weatherSummary',labelText);
  pressed($('star'),favorites.has(state.id));
  const subtitle=['64 × 64',state.paused?tr('Pauza','Paused'):num(state.stats?.fps)+' FPS'];
  put('subtitle',subtitle.join(' · '));
  for (const id of ['pause','miniPause']) {
    const play=state.paused||!state.power;
    icon($(id),play?'play':'pause');
    label($(id),play?tr('Wznów','Resume'):tr('Wstrzymaj','Pause'));
  }
  $('rotation').value=String(state.rotation);
  $('brightness').max=brightnessMax();
  for(const id of ['brightness','speed']) {
    if(!dragging.has(id)&&!waiting)$(id).value=state[id];
    displaySlider(id);
  }
  $('slideInfo').hidden=!state.slideshow;
  $('slideInfo').querySelector('span').textContent=tr('Zmiana co ','Switch every ')+duration(state.slideshow)+' · '+(state.playlist.length||playable().length)+' '+tr('poz.','items');
  pressed($('playlist'),!!state.slideshow);
  $('showBanner').hidden=!showActive();
  highlight();
  renderStats();
  screen();
  paint();
}
const dragging=new Set();
function displaySlider(id) {
  const value=Number($(id).value);
  slider($(id));
  if(id==='brightness'){
    const level=pct(value),limit=pct(brightnessMax());
    put('precise',level);
    $('brightness').setAttribute('aria-valuetext',level+tr(' z ',' of ')+limit);
    $('brightness').classList.toggle('boosted',value>255);
    label($('precise'),tr('Ustaw jasność','Set brightness')+' · '+level+' / '+limit);
  }
  else put('normal',num(value,2)+'×');
}
for (const id of ['brightness','speed']) {
  const input=$(id);
  input.oninput=()=>{
    dragging.add(id);
    displaySlider(id);
    if(id==='brightness')paint();
  };
  input.onchange=async()=>{
    dragging.delete(id);
    await send({[id]:Number(input.value)});
    if(!waiting&&!dragging.has(id))sync();
  };
  input.onpointercancel=()=>{dragging.delete(id);sync()};
}
$('normal').onclick=()=>send({speed:1}).then(sync);
$('rotation').onchange=e=>send({rotation:Number(e.target.value)});
$('power').onclick=()=>send({power:!state.power});
$('pause').onclick=()=>send(state.power?{paused:!state.paused}:{power:true,paused:false});
$('overlay').onclick=()=>send({overlay:!state.overlay});
$('effect').onclick=()=>send({action:current().action});
for(const b of all('.visits [data-visit]'))b.onclick=()=>send({action:b.dataset.visit});
function intervalLabel(value){return value?duration(value):tr('Wył.','Off')}
function syncTimer(){
  const value=state.effect_overrides?.[state.id]??state.auto_effect??0;
  const clock=$('autoCountdown');
  clock.hidden=!value;
  put('effectInterval',intervalLabel(value));
  if(!value)return;
  if(state.paused||!state.power||!state.brightness||showActive()||state.atlas?.pinned||state.atlas?.live)return put('autoCountdown',tr('Pauza','Paused'));
  const ms=Math.max(0,(state.auto_remaining_ms??value*1000)-(performance.now()-lastStatus));
  const left=Math.ceil(ms/1000);
  put('autoCountdown',Math.floor(left/60)+':'+String(left%60).padStart(2,'0'));
}
$('autoEffect').onclick=()=>{
  if(!online||!state)return;
  const id=state.id,module=byId(id),name=nameOf(module);
  const labelText=module.effect[language]||module.action;
  const box=el('div',null,'timerEditor');
  let mix=state.aquarium_mix!==false;
  const reef=el('div',null,'clockOptions');
  const varied=button(tr('Różne zdarzenia','All encounters'),()=>chooseMix(true),'clockOption');
  const shark=button(tr('Tylko rekin','Shark only'),()=>chooseMix(false),'clockOption');
  reef.id='reefTimer';reef.append(varied,shark);
  function chooseMix(value){
    mix=value;pressed(varied,mix);pressed(shark,!mix);
  }
  chooseMix(mix);
  const scope=el('div',null,'clockOptions'),presets=el('div',null,'timerPresets');
  const title=el('strong'),help=el('p'),error=el('p',null,'clockIssue');
  const caption=el('p',tr(
    'Czas płynie podczas odtwarzania na matrycy. Ręczne włączenie efektu lub zmiana sceny zeruje licznik. Trwający efekt pomija kolejne wyzwolenie.',
    'Counts active playback time on the clock. A manual press or scene change restarts the timer. If the effect is still playing, that turn is skipped.'));
  const field=el('div',null,'row timerCustom'),seconds=el('input');
  const description=el('label',tr('Własny odstęp','Custom interval'));
  seconds.type='number';seconds.min=5;seconds.max=3600;seconds.step=1;seconds.inputMode='numeric';
  seconds.id='timerSeconds';description.htmlFor=seconds.id;
  field.append(description,seconds,el('span',tr('s','sec')));
  const global=button(tr('Domyślnie','Default'),()=>selectScope(false),'clockOption');
  const local=button(tr('Ta scena','This scene'),()=>selectScope(true),'clockOption');
  global.id='timerDefault';local.id='timerScene';
  scope.append(global,local);
  const buttons=[];
  let custom=false,chosen,sceneOnly;
  for(const period of [0,10,15,30,60,120,300,600]){
    const b=button(intervalLabel(period),()=>choose(period),'subtle');
    b.dataset.seconds=String(period);
    buttons.push([period,b]);presets.append(b);
  }
  const inherit=button(null,()=>choose(null),'subtle timerInherit','undo');
  inherit.id='timerInherit';inherit.append(el('span'));
  const apply=button(tr('Zastosuj','Apply'),async()=>{
    if(custom&&!validPeriod(chosen)){seconds.reportValidity();return}
    apply.disabled=true;
    const settings={};
    if(sceneOnly){
      const overrides={...state.effect_overrides};
      if(chosen===null)delete overrides[id];
      else overrides[id]=chosen;
      settings.effect_overrides=overrides;
      if(id==='clockwork')settings.aquarium_mix=mix;
    }else settings.auto_effect=chosen;
    const ok=await send(settings);
    if(!box.isConnected)return;
    if(ok){
      closeModal();
      toast(tr('Zapisano odstęp efektu','Effect interval saved'));
    }else{
      error.textContent=tr('Nie udało się zapisać. Spróbuj ponownie.','Could not save. Try again.');
      error.hidden=false;apply.disabled=false;
    }
  },'primary','check');
  apply.id='timerApply';
  function show(){
    const invalid=custom&&(!seconds.value||!seconds.validity.valid||!validPeriod(chosen));
    error.hidden=!invalid;apply.disabled=!!invalid;
    if(invalid)error.textContent=tr('Wpisz od 5 do 3600 pełnych sekund.','Enter 5 to 3600 whole seconds.');
    for(const [v,b] of buttons)pressed(b,chosen===v);
    pressed(inherit,chosen===null);
    const interval=chosen??state.auto_effect;
    const short=state.slideshow && interval>=state.slideshow;
    help.textContent=short?tr('Pokaz może zmienić scenę przed uruchomieniem efektu.','The slideshow may switch scenes before this effect starts.'):
      sceneOnly?tr('Ustawienie dotyczy tylko tej sceny.','Only this scene uses this setting.'):
      tr('Dotyczy wszystkich scen bez własnego odstępu.','Used by every scene without its own interval.');
  }
  function choose(value){
    chosen=value;custom=false;seconds.value=value||'';seconds.placeholder='5–3600';
    show();
  }
  function selectScope(perScene){
    sceneOnly=perScene;pressed(local,sceneOnly);pressed(global,!sceneOnly);
    inherit.hidden=!sceneOnly;
    reef.hidden=!sceneOnly||id!=='clockwork';
    title.textContent=sceneOnly?(id==='clockwork'?name:name+' · '+labelText):tr('Domyślny odstęp efektów','Default effect interval');
    inherit.querySelector('span').textContent=tr('Użyj domyślnego','Use default')+' · '+intervalLabel(state.auto_effect);
    choose(sceneOnly?(state.effect_overrides?.[id]??null):state.auto_effect);
  }
  seconds.oninput=()=>{custom=true;chosen=seconds.valueAsNumber;show()};
  seconds.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();apply.click()}};
  box.append(scope,title,reef,presets,field,error,inherit,help,caption,apply);
  selectScope(id==='clockwork'||state.effect_overrides?.[id]!==undefined);
  modal(tr('Autoefekt','Auto effect'),box);
  $('modal').scrollTop=0;
};
$('stopSlides').onclick=()=>send({slideshow:0});
$('stopStudio').onclick=()=>send({action:'stop_studio'});
for(const action of ['prev','next','restart'])$(action).onclick=()=>send({action});
$('random').onclick=()=>{
  const options=playable().filter(m=>m.id!==state.id&&(filter!=='star'||favorites.has(m.id)));
  if(options.length)selectModule(options[Math.floor(Math.random()*options.length)].id);
  else toast(tr('Brak innych animacji','No other animations'));
};
function selectModule(id){return send({id,slideshow:0})}
$('precise').onclick=()=>{
  const max=brightnessMax(), sample=canvas(),row=el('div',null,'brightnessPresets'),input=el('input');
  const meter=el('output'),limits=el('div',null,'row levelEntry');
  limits.append(input,meter);
  sample.className='square';
  input.type='number'; input.inputMode='numeric'; input.min=0; input.max=max; input.required=true;
  input.value=state.brightness;
  label(input,tr('Jasność od 0 do ','Brightness from 0 to ')+max);
  const preview=()=>{
    const level=Number(input.value);
    meter.textContent=input.validity.valid?pct(level):'—';
    for(const choice of row.children)pressed(choice,choice.value===input.value);
    drawRGB(sample,frame,Math.min(max,Math.max(0,level)));
  };
  for(const value of [0,5,15,32,64,128,191,255,319,383,446,510].filter(v=>v<=max)){
    const choice=button(pct(value),()=>{input.value=value;preview()});
    choice.value=value;
    row.append(choice);
  }
  input.oninput=preview;
  preview();
  const apply=button(tr('Zastosuj','Apply'),()=>{
    if(!input.reportValidity())return;
    closeModal();
    send({brightness:Number(input.value)}).then(sync);
  },'primary');
  input.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();apply.click()}};
  const tip=el('p',tr('Powyżej 100% diody świecą dłużej i rośnie pobór prądu. Podgląd pokazuje kolory do 100%.',
    'Above 100%, LEDs stay on longer and draw more power. The preview tops out at 100%.'));
  tip.hidden=max<=255;
  modal(tr('Jasność','Brightness')+' · 0–'+max,sample,limits,row,tip,apply);
};

// Preserve the original RGB sample. The fixed curve keeps low brightness levels legible.
const pixels=canvas(),ledMask=canvas(512);
const ledCtx=ledMask.getContext('2d');
ledCtx.fillStyle='#fff';
for(let y=4;y<512;y+=8)for(let x=4;x<512;x+=8) {
  ledCtx.beginPath();ledCtx.arc(x,y,3.8,0,Math.PI*2);ledCtx.fill();
}
function drawRGB(target,bytes,brightness=255) {
  const ctx=target.getContext('2d');
  if(!bytes){ctx.clearRect(0,0,64,64);return}
  const img=ctx.createImageData(64,64);
  const factor=Math.pow(Math.min(255,brightness)/255,.38);
  for(let i=0,k=0;i<12288;i+=3,k+=4) {
    img.data[k]=bytes[i]*factor;
    img.data[k+1]=bytes[i+1]*factor;
    img.data[k+2]=bytes[i+2]*factor;
    img.data[k+3]=255;
  }
  ctx.putImageData(img,0,0);
}
function paint() {
  drawRGB(pixels,preview==='off'?null:frame,state?.power?Number($('brightness').value):0);
  const ctx=$('display').getContext('2d');
  ctx.imageSmoothingEnabled=false;
  ctx.clearRect(0,0,512,512);
  ctx.drawImage(pixels,0,0,512,512);
  ctx.globalCompositeOperation='destination-in';
  ctx.drawImage(ledMask,0,0);
  ctx.globalCompositeOperation='source-over';
  const mini=$('miniFrame').getContext('2d');
  mini.clearRect(0,0,64,64);
  mini.drawImage(pixels,0,0);
}
function screen() {
  const error=performance.now()-frameTime>5500;
  let message='';
  if(connecting)message=tr('Łączenie…','Connecting…');
  else if(!online)message='Offline';
  else if(preview==='off')message=tr('Podgląd wyłączony','Preview off');
  else if(!state.power)message=tr('Ekran wyłączony','Screen off');
  else if(!Number($('brightness').value))message=tr('Jasność 0%','Brightness 0%');
  else if(!frame||error)message=tr('Czekam na obraz…','Waiting for frame…');
  put('displayMessage',message);
  const canAim=!message&&!depth&&!$('effect').hidden&&!$('effect').disabled;
  const pond=canAim&&state?.id==='koi',dragon=canAim&&state?.id==='dragon';
  if($('pondHint').hidden===pond)$('pondHint').hidden=!pond;
  if($('dragonHint').hidden===dragon)$('dragonHint').hidden=!dragon;
  $('display').classList.toggle('targetable',pond||dragon);
  put('feedLabel',preview==='live'?tr('Na żywo','Live'):preview==='lite'?'Lite':preview==='eco'?'Eco':tr('Podgląd','Preview'));
  $('feed').classList.toggle('live',online&&preview!=='off'&&state.power&&!error);
  $('feedMode').value=preview;
  $('snap').disabled=!!message;
  $('stage').classList.toggle('depth',depth);
  pressed($('depth'),depth);
}
// Deliver real RGB frames in small batches. Keep at most one outstanding
// request and present frames at the renderer's preview cadence.
let frameTimer,feedRequest=null,feedCursor='0',paintTimer=0,due=0,retryBatches=0;
const pendingFrames=[];
function resetFrames(){
  cancelAnimationFrame(paintTimer);
  paintTimer=due=0;
  feedCursor='0';
  pendingFrames.length=0;
}
function cancelFrames(){
  clearTimeout(frameTimer);
  feedRequest?.abort();
  feedRequest=null;
  resetFrames();
}
function present(bytes){
  frame=bytes;
  frameTime=performance.now();
  ++frameRequests;
  screen();
  paint();
}
function paintNext(now){
  paintTimer=0;
  if(!pendingFrames.length)return;
  if(now>=due-3){
    present(pendingFrames.shift());
    const period=1000/state.preview_hz;
    due=Math.max(due+period,now+period/2);
  }
  if(pendingFrames.length)paintTimer=requestAnimationFrame(paintNext);
}
function enqueue(batch){
  if(batch.reset)resetFrames();
  feedCursor=batch.cursor;
  for(let i=0;i<batch.bytes.length;i+=12288)pendingFrames.push(batch.bytes.subarray(i,i+12288));
  if(!pendingFrames.length)return;
  if(pendingFrames.length>6)pendingFrames.splice(0,pendingFrames.length-5);
  if(!paintTimer){
    const now=performance.now();
    if(!due||now-due>60)due=now;
    paintTimer=requestAnimationFrame(paintNext);
  }
}
function nextFrame(delay) {
  if(delay===0)cancelFrames();
  clearTimeout(frameTimer);
  if(!document.hidden&&!$('gamePad').open&&!$('atlasPanel').open&&page==='home'&&preview!=='off'&&online)frameTimer=setTimeout(fetchFrame,delay);
}
async function fetchFrame() {
  const mini=!visible&&!$('mini').hidden;
  if(feedRequest||document.hidden||$('gamePad').open||$('atlasPanel').open||page!=='home'||preview==='off'||!online||(!visible&&!mini))return;
  const controller=feedRequest=new AbortController();
  const start=performance.now();
  const still=!state.power||!state.brightness||(state.paused&&!showActive());
  const live=preview==='live'&&!mini&&!still&&state.preview_hz===25&&start>=retryBatches;
  try{
    const path=live?'preview?after='+feedCursor+'&deflate=1':'frame';
    const result=await request(path,null,true,controller.signal);
    if(controller.signal.aborted)return;
    if(live)enqueue(result);
    else {resetFrames();present(result)}
  }catch{
    if(controller.signal.aborted)return;
    if(live)retryBatches=performance.now()+15000;
    resetFrames();
    screen();
  }
  finally {
    if(feedRequest===controller){
      feedRequest=null;
      const period=preview==='eco'||mini?2000:still?1100:live?120:165;
      nextFrame(Math.max(15,period-(performance.now()-start)));
    }
  }
}
function setPreview(next) {
  preview=next;
  retryBatches=0;
  save('preview',next);
  if(preview==='off')frame=null;
  screen();
  paint();
  nextFrame(0);
}
$('feedMode').onchange=e=>setPreview(e.target.value);
$('feed').onclick=()=>{
  const choices=[['live',tr('Na żywo','Live')+' · 25 FPS','eye'],['lite','Lite · 6 FPS','eye'],
    ['eco','Eco · 2 s','leaf'],['off',tr('Wyłącz podgląd','Preview off'),'blind']];
  modal(tr('Podgląd matrycy','Matrix preview'),...choices.map(([value,text,name])=>button(text,()=>{
    setPreview(value);
    closeModal();
  },preview===value?'tinted':'subtle',name)));
};
$('snap').onclick=()=>pixels.toBlob(blob=>{if(blob)download(blob,'Clockpit-'+state.id+'.png')});
function expand(on) {
  document.body.classList.toggle('expanded',on);
  icon($('expand'),on?'shrink':'expand');
  label($('expand'),on?tr('Pomniejsz','Shrink'):tr('Powiększ','Expand'));
  nav();
}
$('expand').onclick=()=>expand(!document.body.classList.contains('expanded'));
let gesture=null,angle=-24;
$('depth').onclick=()=>{
  depth=!depth;
  angle=-24;
  $('stage').style.removeProperty('--angle');
  save('depth',depth);
  screen();
};
$('stage').onpointerdown=e=>{
  if(!e.isPrimary||e.button!==0)return;
  const aim=e.target===$('display')&&e.target.classList.contains('targetable');
  gesture={x:e.clientX,y:e.clientY,angle,target:aim?state.id:null};
  $('stage').setPointerCapture(e.pointerId);
};
$('stage').onpointermove=e=>{
  if(!gesture)return;
  if(Math.hypot(e.clientX-gesture.x,e.clientY-gesture.y)>9)gesture.target=null;
  if(!depth)return;
  angle=Math.max(-65,Math.min(65,gesture.angle+(e.clientX-gesture.x)*.5));
  $('stage').style.setProperty('--angle',angle+'deg');
};
$('stage').onpointerup=e=>{
  if(!gesture)return;
  const dx=e.clientX-gesture.x,dy=e.clientY-gesture.y;
  if(!depth&&Math.abs(dx)>50&&Math.abs(dx)>Math.abs(dy)*1.6)$(dx>0?'prev':'next').click();
  else if(gesture.target&&gesture.target===state?.id&&$('display').classList.contains('targetable')&&Math.hypot(dx,dy)<=9){
    const box=$('display').getBoundingClientRect();
    const x=Math.floor(64*(e.clientX-box.left)/box.width);
    const y=Math.floor(64*(e.clientY-box.top)/box.height);
    if(x>=0&&x<64&&y>=0&&y<64)send(gesture.target==='koi'
      ?{action:'feed',bait:[x,y]}:{action:'firebreath',focus:[x,y]});
  }
  gesture=null;
};
$('stage').onpointercancel=()=>{gesture=null};

// Gallery thumbnails are actual device renders. Limit transfers on the Pi and cache per session.
const thumbnails=new Map();
let thumbPending=[],thumbBusy=false;
function exposeThumbnail(bytes) {
  // Lift dim renders and add one pixel of spill to very fine lines at thumbnail size.
  let peak=0,sum=0;
  for(const n of bytes){peak=Math.max(peak,n);sum+=n}
  if(!peak)return bytes;
  if(peak<185)return bytes.map(n=>Math.round(n*220/peak));
  if(sum/bytes.length>=2)return bytes;
  const result=bytes.slice();
  for(let i=0;i<bytes.length;i++) {
    if(!bytes[i])continue;
    const glow=Math.round(160*Math.sqrt(bytes[i]/255));
    for(const delta of [-192,192,-3,3]) {
      const j=i+delta;
      if(j<0||j>=bytes.length||Math.abs(delta)===3&&Math.floor(i/192)!==Math.floor(j/192))continue;
      result[j]=Math.max(result[j],glow);
    }
  }
  return result;
}
async function loadThumbnails() {
  if(thumbBusy||document.hidden)return;
  thumbBusy=true;
  while(thumbPending.length&&!document.hidden) {
    const id=thumbPending.shift();
    if(thumbnails.has(id))continue;
    try{
      const data=exposeThumbnail(await request('thumb/'+encodeURIComponent(id),null,true));
      thumbnails.set(id,data);
      for(const c of all('canvas[data-thumb]'))if(c.dataset.thumb===id)drawRGB(c,data);
    }catch{ /* retry next time the gallery is built */ }
  }
  thumbBusy=false;
}
function thumbnail(id) {
  const c=canvas();
  c.dataset.thumb=id;
  if(thumbnails.has(id))drawRGB(c,thumbnails.get(id));
  else if(!thumbPending.includes(id))thumbPending.push(id);
  return c;
}
function validScene(s) {
  return s&&typeof s.name==='string'&&s.name.trim()&&s.name.length<=32&&byId(s.id)&&
    Number.isInteger(s.brightness)&&s.brightness>=0&&s.brightness<=510&&typeof s.overlay==='boolean'&&
    Number.isFinite(s.speed)&&s.speed>=.25&&s.speed<=3&&
    (s.clock===undefined||validClock(s.clock))&&(s.details===undefined||validDetails(s.details));
}
function validClock(c) {
  const keys=['layout','font','size','opacity','backdrop','x','y'];
  return c && typeof c==='object' && Object.keys(c).every(k=>keys.includes(k)||k==='face') &&
    (c.face===undefined||['horizon','orbit','metro','classic'].includes(c.face)) &&
    ['auto','inline','stacked'].includes(c.layout) && ['pixel','mono','segment'].includes(c.font) &&
    Number.isInteger(c.size) && c.size>=0 && c.size<=4 &&
    keys.slice(3).every(k=>Number.isInteger(c[k])&&c[k]>=0&&c[k]<=100);
}
function validDetails(d) {
  function validBadge(b){
    const toggles=['auto','enabled','face'],values=['opacity','backdrop','x','y'];
    return b&&typeof b==='object'&&Object.keys(b).every(k=>[...toggles,...values,'size'].includes(k))&&
      toggles.every(k=>typeof b[k]==='boolean')&&[1,2].includes(b.size)&&
      values.every(k=>Number.isInteger(b[k])&&b[k]>=0&&b[k]<=100);
  }
  return d&&typeof d==='object'&&Object.keys(d).every(k=>['date','weather','units','format'].includes(k))&&
    validBadge(d.date)&&validBadge(d.weather)&&['C','F','icon'].includes(d.units)&&['dmy','mdy','dot'].includes(d.format);
}
function sceneData({id,brightness,speed,overlay,clock,details}){
  // The location stays on the device. Share only presentation choices.
  return {id,brightness,speed,overlay,...(clock?{clock:{...clock}}:{}),
    ...(details?{details:{...details,date:{...details.date},weather:{...details.weather}}}:{})};
}
function describe(s) {return [nameOf(byId(s.id)),pct(s.brightness),num(s.speed,2)+'×',s.overlay?tr('Zegar','Clock'):''].filter(Boolean).join(' · ')}
function supportsLevel(s) {
  if(s.brightness<=brightnessMax())return true;
  toast(tr('To urządzenie obsługuje maksymalnie 100%.','This device supports up to 100% brightness.'));
  return false;
}
function applyScene(s) {if(supportsLevel(s))send({...sceneData(s),slideshow:0})}
function highlight() {
  for(const node of all('[data-module]')) {
    const active=state?.id===node.dataset.module&&!showActive();
    pressed(node,active);
    const indicator=node.querySelector('i');
    indicator.hidden=!active&&!favorites.has(node.dataset.module);
    icon(indicator,active?'check':'star');
    node.disabled=!online;
  }
}
function gallery() {
  const tiles=$('tiles'), saved=filter==='saved';
  for(const node of all('[data-filter]'))pressed(node,node.dataset.filter===filter);
  tiles.replaceChildren();
  $('addScene').hidden=!saved;
  if(saved) {
    for(const s of scenes.filter(validScene)) {
      const row=el('div',null,'scene row');
      const text=el('span',s.name);
      text.append(el('small',describe(s)));
      const b=button(null,()=>applyScene(s),'');
      b.dataset.device='';
      b.disabled=!online;
      b.append(thumbnail(s.id),text);
      row.append(b,tool('trash',tr('Usuń','Remove'),()=>{
        scenes=scenes.filter(scene=>scene!==s);
        save('scenes',scenes);
        gallery();
      }));
      tiles.append(row);
    }
  }else{
    for(const m of modules().filter(m=>filter==='all'||(filter==='plus'?m.group==='plus':favorites.has(m.id)))) {
      const b=button(null,()=>selectModule(m.id),'tile');
      b.dataset.module=m.id;
      b.append(thumbnail(m.id),el('span',nameOf(m)),symbol('star'));
      tiles.append(b);
    }
    highlight();
  }
  put('count',tiles.childElementCount);
  $('galleryTip').hidden=!!tiles.childElementCount||!state;
  put('galleryTip',saved?tr('Zapisz animację razem z jasnością, tempem i zegarem.','Save the current animation with brightness, speed and clock settings.'):
    tr('Dotknij gwiazdki przy odtwarzaczu, aby dodać animację.','Tap the star on the player to add an animation.'));
  loadThumbnails();
}
for(const b of all('[data-filter]'))b.onclick=()=>{filter=b.dataset.filter;gallery()};
$('star').onclick=()=>{
  const id=state.id;
  if(favorites.has(id))favorites.delete(id);
  else favorites.add(id);
  save('stars',[...favorites]);
  pressed($('star'),favorites.has(id));
  gallery();
};
$('saveScene').onclick=$('addScene').onclick=()=>{
  const data=sceneData(state);
  nameDialog(tr('Zapisz scenę','Save scene'),nameOf(current()),name=>{
    scenes=[{name,...data},...scenes.filter(s=>s.name!==name)].slice(0,24);
    save('scenes',scenes);
    if(filter==='saved')gallery();
    toast(tr('Zapisano w scenach','Saved to scenes'));
  });
};
const playable=()=>modules().filter(m=>!['telemetry','networkaddress'].includes(m.id));
$('playlist').onclick=()=>{
  let ids=state.playlist.length?[...state.playlist]:playable().map(m=>m.id);
  const list=el('div',null,'list'),interval=el('input'),controls=el('div',null,'row wrap');
  interval.type='number'; interval.min=5; interval.max=3600; interval.value=state.slideshow||30; interval.required=true;
  interval.id='interval'; interval.inputMode='numeric';
  const text=el('label',tr('Czas animacji (s)','Seconds per animation'));
  text.htmlFor='interval';
  const row=el('div',null,'row');
  row.append(text,interval);
  const start=button(tr('Uruchom pokaz','Start slideshow'),()=>{
    if(!interval.reportValidity()||!ids.length)return;
    const standard=ids.join(',')===playable().map(m=>m.id).join(',');
    send({id:ids[0],slideshow:Number(interval.value),playlist:standard?[]:ids});
    closeModal();
  },'primary','play');
  function rebuild() {
    const top=list.scrollTop;
    list.replaceChildren();
    for(const id of [...ids,...modules().map(m=>m.id).filter(k=>!ids.includes(k))]) {
      const index=ids.indexOf(id);
      const item=el('div',null,'row'),name=el('label'),check=el('input');
      check.type='checkbox';check.checked=index>=0;
      check.onchange=()=>{
        if(check.checked)ids.push(id);
        else ids.splice(index,1);
        rebuild();
      };
      name.append(check,nameOf(byId(id)));
      item.append(name);
      if(index>=0)for(const d of [-1,1]) {
        const move=tool('chevron',d<0?tr('W górę','Move up'):tr('W dół','Move down'),()=>{
          [ids[index],ids[index+d]]=[ids[index+d],ids[index]];
          rebuild();
        });
        move.firstChild.style.transform='rotate('+(d*90)+'deg)';
        move.disabled=index+d<0||index+d>=ids.length;
        item.append(move);
      }
      list.append(item);
    }
    list.scrollTop=top;
    start.disabled=!ids.length;
    start.lastChild.textContent=tr('Uruchom pokaz','Start slideshow')+' · '+ids.length;
  }
  function preset(text,match) {
    controls.append(button(text,()=>{ids=modules().filter(match).map(m=>m.id);rebuild()}));
  }
  preset(tr('Animacje','Animations'),m=>playable().includes(m));
  preset(tr('Ulubione','Favorites'),m=>favorites.has(m.id));
  preset(tr('Wyczyść','Clear'),()=>false);
  modal(tr('Lista pokazu','Slideshow playlist'),
    el('p',tr('Pokaz działa na urządzeniu także po zamknięciu przeglądarki.','Playback continues on the device when you close the browser.')),
    row,controls,list,start);
  rebuild();
};
function search() {
  const input=el('input'),list=el('div',null,'list');
  input.type='search';
  input.placeholder=tr('Animacje, sceny, zakładki…','Animations, scenes, tabs…');
  label(input,input.placeholder);
  const items=[];
  for(const m of modules())items.push([nameOf(m),m.pl+' '+m.en,'grid',()=>{selectModule(m.id);go('home')}]);
  for(const s of scenes.filter(validScene))items.push([s.name,describe(s),'scenes',()=>{applyScene(s);go('home')}]);
  for(const node of all('nav button'))items.push([node.textContent.trim(),'',node.querySelector('i').dataset.icon,()=>node.click()]);
  function plain(s){return s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replaceAll('ł','l')}
  let selected=0;
  function highlight(index) {
    const matches=Array.from(list.children);
    if(!matches.length)return;
    matches[selected]?.removeAttribute('aria-current');
    selected=(index+matches.length)%matches.length;
    matches[selected].setAttribute('aria-current','true');
    matches[selected].scrollIntoView({block:'nearest'});
  }
  input.oninput=()=>{
    list.replaceChildren();
    for(const [text,alias,name,run] of items) {
      if(plain(text+' '+alias).includes(plain(input.value.trim())))list.append(button(text,()=>{closeModal();run()},'',name));
    }
    highlight(0);
  };
  input.onkeydown=e=>{
    if(e.key==='Enter'){e.preventDefault();list.children[selected]?.click()}
    if(['ArrowDown','ArrowUp'].includes(e.key)){e.preventDefault();highlight(selected+(e.key==='ArrowDown'?1:-1))}
  };
  modal(tr('Szukaj','Search'),input,list);
  input.oninput();
  input.focus();
}
$('search').onclick=search;
document.addEventListener('keydown',e=>{
  if($('modal').open||$('gamePad').open||$('atlasPanel').open||e.target.matches('input,select,textarea'))return;
  if(e.key==='Escape')expand(false);
  if(e.key==='/'||(e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='k') {
    e.preventDefault();search();
  }
});

// History lives in this tab. Missing readings leave gaps in the series.
const fields=[
  ['fps','Klatki animacji','Animation rate','FPS','activity',1],
  ['scan_hz','Odświeżanie LED','LED refresh','Hz','matrix',1],
  ['render_ms','Renderowanie','Render time','ms','timer',2],
  ['peak_channels','Kanały LED','LED channels','/ 80','layers',0],
  ['cpu_pct','Użycie CPU','CPU usage','%','cpu',1],
  ['temp_c','Temperatura CPU','CPU temperature','°C','thermo',1],
  ['cpu_mhz','Taktowanie CPU','CPU frequency','MHz','activity',0],
  ['load1','Obciążenie 1 min','Load 1 min','','timer',2],
  ['ram_used_mb','Zajęta RAM','RAM used','MiB','memory',1],
  ['process_mb','Proces Clockpit+','Clockpit+ process','MiB','memory',1],
  ['disk_used_gb','Zajęte miejsce','Disk used','GiB','folder',2],
  ['core_v','Rdzeń SoC','SoC core','V','bolt',3],
  ['wifi_dbm','Sygnał Wi-Fi','Wi-Fi signal','dBm','wifi',0],
  ['rx_kbps','Pobieranie','Download','kb/s','download',1],
  ['tx_kbps','Wysyłanie','Upload','kb/s','upload',1],
  ['preview_fps','Podgląd WWW','Web preview','FPS','eye',1]
];
const colors=['#ff885a','#36c6b5','#7ea6fb','#c494ff'];
const samples=[];
let lastSample=performance.now();
function sample() {
  const now=performance.now(),delta=now-lastSample;
  previewRate=delta>0&&delta<9000?frameRequests*1000/delta:null;
  lastSample=now;
  frameRequests=0;
  samples.push({...state.stats,preview_fps:previewRate,stamp:new Date().toISOString()});
  if(samples.length>120)samples.shift();
}
function graph(target,values,color) {
  const width=target.width,height=target.height,ctx=target.getContext('2d');
  ctx.clearRect(0,0,width,height);
  const known=values.filter(Number.isFinite);
  if(!known.length)return;
  const min=Math.min(...known),max=Math.max(...known);
  const grad=ctx.createLinearGradient(0,0,0,height);
  grad.addColorStop(0,color+'55');grad.addColorStop(1,color+'00');
  const x=i=>values.length===1?width/2:5+i*(width-10)/(values.length-1);
  const y=v=>max===min?height/2:9+(max-v)*(height-18)/(max-min);
  ctx.strokeStyle=color;
  ctx.lineWidth=4;
  ctx.lineJoin='round';
  let i=0;
  while(i<values.length){
    if(!Number.isFinite(values[i])){++i;continue}
    const start=i;
    ctx.beginPath();ctx.moveTo(x(i),y(values[i]));
    while(i+1<values.length&&Number.isFinite(values[i+1])) {
      ++i;ctx.lineTo(x(i),y(values[i]));
    }
    ctx.stroke();
    ctx.lineTo(x(i),height);ctx.lineTo(x(start),height);ctx.closePath();
    ctx.fillStyle=grad;ctx.fill();
    ctx.beginPath();ctx.arc(x(i),y(values[i]),5,0,2*Math.PI);
    ctx.fillStyle=color;ctx.fill();
    ++i;
  }
}
function chartDetail(index) {
  const [key,pl,en,unit,,digits]=fields[index];
  const chart=canvas(800),data=el('div',null,'row');
  chart.height=340;chart.className='chart';data.id='chartData';
  const lines=el('p');
  const draw=()=>{
    const series=samples.map(s=>s[key]),known=series.filter(Number.isFinite);
    graph(chart,series,colors[index%4]);
    data.replaceChildren();
    if(known.length) {
      const avg=known.reduce((sum,n)=>sum+n,0)/known.length;
      for(const [name,value] of [['Min',Math.min(...known)],[tr('Śr.','Mean'),avg],['Max',Math.max(...known)]]) {
        const node=el('div');node.append(el('small',name),el('div',num(value,digits)+' '+unit));
        data.append(node);
      }
    }
    lines.textContent=known.length?tr('Liczba odczytów w tej karcie przeglądarki','Readings captured in this tab')+' · '+known.length:tr('Brak odczytu','No reading');
  };
  activeChart=draw;
  draw();
  modal(tr(pl,en),chart,data,lines);
}
$('modal').addEventListener('close',()=>activeChart=null);
function setupMetrics() {
  for(const [group,keys] of [['metrics',null],['quickMetrics',['fps','temp_c','cpu_pct']]]) {
    const target=$(group);
    target.replaceChildren();
    fields.forEach(([key,pl,en,unit,name],i)=>{
      if(keys&&!keys.includes(key))return;
      const title=el('span',tr(pl,en));
      title.prepend(symbol(name));
      const b=button(null,()=>chartDetail(i),'metric'),chart=canvas(480);
      chart.height=110;
      b.dataset.field=i;
      b.style.setProperty('--chart',colors[i%4]);
      b.append(title,el('b','—'),chart);
      target.append(b);
    });
  }
}
function renderStats() {
  if(!state)return;
  const stats=state.stats;
  if($('modal').open)activeChart?.();
  for(const b of all('.metric')) {
    if(b.parentElement.id==='metrics'?page!=='telemetry':page!=='home')continue;
    const i=Number(b.dataset.field),[key,,,unit,,digits]=fields[i];
    const value=key==='preview_fps'?previewRate:stats[key];
    const text=b.querySelector('b');
    text.replaceChildren(num(value,digits));
    if(Number.isFinite(value))text.append(el('small',unit));
    graph(b.querySelector('canvas'),samples.slice(-45).map(s=>s[key]),colors[i%4]);
  }
  if(page!=='telemetry')return;
  put('sampling',tr('Dotknij pomiaru, aby otworzyć wykres. W tej karcie zapisano ','Tap a reading to open its chart. This tab has ')+samples.length+
    tr(' z 120 próbek. Kreska oznacza brak odczytu.',' of 120 samples. A dash means no reading.'));
  const groups=$('diagnostics');
  groups.replaceChildren();
  function group(icon,pl,en,entries,note) {
    const article=el('article',null,'card'),title=el('h2',tr(pl,en)),dl=el('dl');
    title.prepend(symbol(icon));
    for(const [label,value] of entries) {
      const row=el('div');
      row.append(el('dt',label),el('dd',value==null||value===''?'—':value));
      dl.append(row);
    }
    article.append(title,dl);
    if(note)article.append(el('p',note));
    groups.append(article);
  }
  const reading=(n,unit,digits=1)=>Number.isFinite(n)?num(n,digits)+' '+unit:'—';
  group('matrix','Wyświetlacz','Display',[
    [tr('Sterownik','Driver'),stats.driver],
    [tr('Moduł','Module'),playingName()],
    [tr('Jasność','Brightness'),pct(state.brightness)+' · '+state.brightness+'/'+brightnessMax()],
    [tr('Klatki','Frames'),num(stats.frames,0)],
    [tr('Pominięte','Skipped'),num(stats.skipped,0)],
    [tr('Błędy skanowania','Scan errors'),num(stats.scan_errors,0)]
  ],tr('Kanały LED to szczytowa liczba świecących składowych RGB w parze wierszy. Limit wynosi 80.',
       'LED channels show the peak number of lit RGB components in a pair of rows. The limit is 80.'));
  group('cpu','Raspberry Pi','Raspberry Pi',[
    ['Model',stats.model],['System',stats.os],
    [tr('Czas pracy','Uptime'),duration(stats.uptime_s)],
    [tr('Pamięć RAM','Total RAM'),reading(stats.ram_total_mb,'MiB')],
    [tr('Dysk','Disk capacity'),reading(stats.disk_total_gb,'GiB')]
  ]);
  group('wifi','Sieć i czas','Network & time',[
    [tr('Nazwa hosta','Hostname'),stats.hostname],[tr('Adres IP','IP address'),stats.ip],
    [tr('Siła sygnału','Signal strength'),reading(stats.wifi_dbm,'dBm',0)],
    [tr('Czas urządzenia','Device time'),stats.time],
    ['NTP',stats.ntp==null?'—':stats.ntp?tr('Zsynchronizowany','Synchronized'):tr('Brak synchronizacji','Unsynchronized')]
  ]);
  group('bolt','Zasilanie i temperatura','Power & temperature',[
    [tr('Napięcie rdzenia','Core voltage'),reading(stats.core_v,'V',3)],
    [tr('Źródło odczytu','Reading source'),stats.voltage_source],
    [tr('Napięcie wejściowe','Input voltage'),reading(stats.input_v,'V',3)],
    [tr('Temperatura CPU','CPU temperature'),reading(stats.temp_c,'°C')],
    [tr('Ograniczenia SoC','Throttling'),stats.throttled]
  ],tr('Napięcie rdzenia dotyczy układu SoC. Pi Zero 2 W nie mierzy bezpośrednio napięcia zasilacza.',
       'Core voltage refers to the SoC. Pi Zero 2 W cannot directly measure the power supply voltage.'));
}
$('exportStats').onclick=()=>{
  const keys=['stamp',...fields.map(row=>row[0]),'frames','skipped','uptime_s','input_v','ram_total_mb','disk_total_gb'];
  const rows=samples.map(s=>keys.map(k=>k==='stamp'||Number.isFinite(s[k])?s[k]:'').join(','));
  download([keys.join(','),...rows].join('\r\n'),'Clockpit-telemetry.csv','text/csv');
};

function settingsData(s) {
  const {rotation,slideshow,playlist,power,paused}=s;
  const scene=sceneData(s);
  // Saved scenes keep the active placement. A device backup carries the
  // original defaults and the complete module table, just like settings.json.
  if(s.position_defaults){
    Object.assign(scene.clock,s.position_defaults.time);
    for(const id of ['date','weather'])Object.assign(scene.details[id],s.position_defaults[id]);
  }
  return {...scene,positions:s.positions??{},rotation,slideshow,playlist,power,paused,
    auto_effect:s.auto_effect??0,effect_overrides:{...s.effect_overrides},aquarium_mix:s.aquarium_mix??true};
}
function validPositions(table){
  if(table===undefined)return true;
  const object=v=>v&&typeof v==='object'&&!Array.isArray(v);
  const coordinate=v=>Number.isInteger(v)&&v>=0&&v<=100;
  return object(table)&&Object.entries(table).every(([id,layers])=>{
    const item=byId(id);
    return item&&item.group!=='device'&&object(layers)&&Object.keys(layers).length>0&&
      Object.entries(layers).every(([key,p])=>object(p)&&Object.keys(p).length===3&&
        coordinate(p.x)&&coordinate(p.y)&&(key==='time'?['auto','inline','stacked'].includes(p.layout):
          (key==='date'||key==='weather')&&typeof p.auto==='boolean'));
  });
}
function validPeriod(s){return Number.isInteger(s)&&(s===0||s>=5&&s<=3600)}
function validTimers(s){
  if(s.aquarium_mix!==undefined&&typeof s.aquarium_mix!=='boolean')return false;
  if(s.auto_effect!==undefined&&!validPeriod(s.auto_effect))return false;
  const overrides=s.effect_overrides;
  return overrides===undefined||!!overrides&&typeof overrides==='object'&&!Array.isArray(overrides)&&
    Object.entries(overrides).every(([key,v])=>byId(key)&&validPeriod(v));
}
$('backup').onclick=()=>{
  const data={clockpit:1,settings:settingsData(state),favorites:[...favorites],scenes:scenes.filter(validScene)};
  download(JSON.stringify(data,null,2),'Clockpit-config.json','application/json');
};
$('restore').onclick=()=>$('configFile').click();
function validBackup(data) {
  if(data?.clockpit!==1||!data.settings)return false;
  const s=data.settings;
  const ids=list=>Array.isArray(list)&&list.every(byId)&&new Set(list).size===list.length;
  return validScene({...s,name:'x'})&&validTimers(s)&&s.position_defaults===undefined&&validPositions(s.positions)&&
    [0,90,180,270].includes(s.rotation)&&
    Number.isInteger(s.slideshow)&&(s.slideshow===0||s.slideshow>=5&&s.slideshow<=3600)&&
    typeof s.power==='boolean'&&typeof s.paused==='boolean'&&ids(s.playlist)&&ids(data.favorites)&&
    Array.isArray(data.scenes)&&data.scenes.length<=24&&data.scenes.every(validScene);
}
$('configFile').onchange=async e=>{
  const file=e.target.files[0];e.target.value='';
  if(!file)return;
  try {
    if(file.size>65536)throw Error();
    const data=JSON.parse(await file.text());
    if(!validBackup(data))throw Error();
    const settings=settingsData(data.settings);
    if(!supportsLevel(settings))return;
    const apply=button(tr('Zastąp ustawienia','Replace settings'),async()=>{
      apply.disabled=true;
      closeModal();
      if(await send(settings)){
        favorites=new Set(data.favorites);
        scenes=data.scenes.map(s=>({...sceneData(s),name:s.name}));
        save('stars',[...favorites]);save('scenes',scenes);
        gallery();sync();
        toast(tr('Wczytano konfigurację','Configuration restored'));
      }
    },'primary');
    modal(tr('Wczytać kopię?','Restore backup?'),
      el('strong',describe(settings)+' · '+settings.rotation+'°'),
      el('p',[settings.power?(settings.paused?tr('Pauza','Paused'):tr('Odtwarzanie','Playing')):tr('Ekran wyłączony','Screen off'),
        tr('Pokaz','Slideshow')+' '+(settings.slideshow?duration(settings.slideshow):tr('wyłączony','off')),
        tr('Sceny','Scenes')+' '+data.scenes.length,tr('Ulubione','Favorites')+' '+data.favorites.length].join(' · ')),
      el('p',tr('Kopia zastąpi ustawienia urządzenia, sceny i ulubione.','The backup will replace device settings, scenes and favorites.')),apply);
  }catch{toast(tr('Nieprawidłowa kopia ustawień','Invalid backup file'))}
};
document.addEventListener('visibilitychange',()=>{
  clearTimeout(pollTimer);
  cancelFrames();
  if(document.hidden)workshop.stop(true);
  else {scheduleState(0);nextFrame(0);loadThumbnails()}
});
document.addEventListener('DOMContentLoaded',()=>{
  for(const node of all('[data-icon]'))icon(node,node.dataset.icon);
  for(const node of all('input[type=range]'))slider(node);
  theme(get('theme','dark'));
  translate();
  nav();
  poll();
  setInterval(tick,500);
});
