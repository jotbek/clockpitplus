// Pixel Studio media. Only the flattened 64 × 64 RGB samples leave this tab.
'use strict';
const mediaStudio=(()=>{
  const size=64*64*3, maxFrames=300;
  const display=$('mediaCanvas'),scratch=canvas(),ctx=scratch.getContext('2d',{alpha:false,willReadFrequently:true});
  const number=id=>Number($(id).value);
  const clamp=(n,lo,hi)=>Math.max(lo,Math.min(n,hi));
  const output=(id,value)=>{
    document.querySelector('output[for="'+id+'"]').textContent=value;
    $(id).setAttribute('aria-valuetext',value);
    slider($(id));
  };
  const timecode=seconds=>Math.floor(seconds/60)+':'+String(Math.floor(seconds%60)).padStart(2,'0')+'.'+Math.floor(seconds*10+.0001)%10;
  let source=null,fit='cover',turn=0,panX=0,panY=0;
  let cache=null,index=0,current=null,playing=0,action=null,seeking=null;
  const rate=()=>source?.video?number('mediaFPS'):1;
  const count=()=>source?.video?number('mediaLength'):1;
  const begin=()=>source?.video?number('mediaStart'):0;
  const tones=['mediaLight','mediaContrast','mediaSaturation'];
  const points=new Map();

  // A small original pixel landscape for the empty import screen.
  function sample() {
    const art=$('mediaSample').getContext('2d');
    const rand=i=>Math.abs(Math.sin(i*37.31+1.5)*1493.31)%1;
    const sky=art.createLinearGradient(0,0,0,64);
    for(const [p,c] of [[0,'#10123d'],[.25,'#6135a2'],[.48,'#fd6474'],[.62,'#ffc471'],[.63,'#753f97'],[1,'#162047']])
      sky.addColorStop(p,c);
    art.fillStyle=sky;art.fillRect(0,0,64,64);
    const line=(x,y,w,c)=>{art.fillStyle=c;art.fillRect(x,y,w,1)};
    for(let i=0;i<56;i++)line(Math.floor(rand(i)*64),Math.floor(rand(i+100)*23),1,i%3?'#ffeeee88':'#fff');
    for(let y=-9;y<=9;y++){
      const radius=Math.round(Math.sqrt(81-y*y));
      line(40-radius,23+y,radius*2+1,y<0?'#ffeaa1':'#ffb46f');
    }
    for(let i=0;i<18;i++)line(Math.floor(rand(200+i)*60),16+Math.floor(rand(i)*16),Math.floor(rand(i+66)*12)+3,'#fd808777');
    for(let k=0;k<3;k++){
      for(let x=0;x<64;x++){
        const ridge=Math.round(32+4*k+Math.sin(.19*x+2*k)*4-8*Math.abs(x-37)/37+2*rand(x+200*k));
        art.fillStyle=['#7b4291','#3d296b','#201a49'][k];
        art.fillRect(x,ridge,1,42-ridge);
      }
    }
    for(let y=42;y<64;y++){
      const d=Math.round((rand(y)-.5)*10),r=Math.floor(2+rand(y+70)*6);
      if(y%3)line(40-r+d,y,2*r,'#ff836fa8');
      for(let i=0;i<3;i++)line(Math.floor(64*rand(i*60+y)),y,Math.round(rand(y+i)*12),i?'#18163466':'#e886ff66');
    }
    for(let x=0;x<64;x++){
      const bank=63-Math.floor(18*Math.max(0,1-x/39,1-(63-x)/18)**1.4);
      art.fillStyle='#0c1028';art.fillRect(x,bank,1,64-bank);
      if((x<25||x>51)&&x%4===1){
        const h=Math.round((64-bank)*(.6+rand(x)) + 6);
        for(let y=0;y<h;y++){
          const r=Math.floor(y*.16*(.65+(y%5)*.11));
          line(x-r,bank-h+y,2*r+1,'#0c1028');
        }
      }
    }
  }
  sample();

  function sync(){
    $('ytSend').disabled=$('mediaSend').disabled=!online||!!action||!source;
    $('mediaSave').disabled=!!action||!source;
    $('projects').disabled=!!action||youtubeStudio.sharing;
    $('mediaPlay').disabled=!source||!!action;
    $('copyToPixels').disabled=$('exportMedia').disabled=!current||!!action||!!seeking;
    $('mediaLoaded').inert=$('mediaDrop').inert=!!action;
    $('mediaProgress').hidden=!action;
    $('mediaCancel').disabled=!!action?.committing;
  }
  function message(text=''){
    put('mediaError',text);
    $('mediaError').hidden=!text;
  }
  function progress(title,fraction){
    put('mediaStatus',title+(fraction==null?'':' · '+Math.round(fraction*100)+'%'));
    if(fraction==null)$('mediaBar').removeAttribute('value');
    else $('mediaBar').value=Math.round(fraction*100);
  }
  function stopPlay(){
    if(playing)cancelAnimationFrame(playing);
    playing=0;
    icon($('mediaPlay'),'play');
    label($('mediaPlay'),tr('Podgląd pętli','Preview loop'));
  }
  function stop(background=false){
    stopPlay();
    if(action&&!action.committing)action.controller.abort();
    points.clear();
    if(background===true)youtubeStudio.background();
    else if(youtubeStudio.visible){youtubeStudio.hide();localize()}
  }
  function check(signal){
    if(signal.aborted)throw new DOMException('Cancelled','AbortError');
  }
  function discard(item){
    if(!item?.url)return;
    const node=item.node;
    if(item.video)node.pause();
    node.removeAttribute('src');
    if(item.video)node.load();
    if(item.url.startsWith('blob:'))URL.revokeObjectURL(item.url);
  }
  function failure(error){
    const text=error.name==='TypeError'||error.name==='AbortError'?
      tr('Brak połączenia. Spróbuj ponownie.','Connection failed. Please try again.'):error.message;
    message(text);
    if($('mediaError').getBoundingClientRect().top<0)toast(text);
  }
  async function run(task){
    if(action)return;
    message();
    stopPlay();
    seeking?.abort();
    seeking=null;
    const controller=new AbortController();
    action={controller,committing:false};
    sync();
    try {await task(controller.signal)}
    catch(error){if(!controller.signal.aborted)failure(error)}
    finally {
      action=null;sync();
      if(source&&!playing&&!cache)preview();
    }
  }
  $('mediaCancel').onclick=stop;
  function mediaError(){
    return Error(tr('Nie udało się odczytać tego pliku. Spróbuj JPG, PNG lub MP4 (H.264).',
      'Could not decode this file. Try a JPG, PNG or MP4 (H.264).'));
  }
  // Check readyState as well as events. Some mobile browsers omit loadeddata.
  function waitFor(node,events,ready,signal,timeout=14000){
    check(signal);
    return new Promise((resolve,reject)=>{
      function done(error){
        clearTimeout(timer);
        for(const name of events)node.removeEventListener(name,test);
        node.removeEventListener('error',failed);
        signal.removeEventListener('abort',cancel);
        if(error)reject(error);else resolve();
      }
      const test=()=>{if(ready())done()};
      const failed=()=>done(mediaError());
      const cancel=()=>done(new DOMException('Cancelled','AbortError'));
      const timer=setTimeout(()=>ready()?done():failed(),timeout);
      for(const name of events)node.addEventListener(name,test);
      node.addEventListener('error',failed,{once:true});
      signal.addEventListener('abort',cancel,{once:true});
      if(node.error)failed();else test();
    });
  }
  async function seek(item,time,signal){
    check(signal);
    if(item.samples||item.rasters){
      const frames=item.samples||item.rasters;
      const i=clamp(Math.floor(time*item.fps+.00001),0,frames.length-1);
      if(item.rasters)item.node.getContext('2d').putImageData(frames[i],0,0);
      else drawRGB(item.node,frames[i]);
      return;
    }
    const video=item.node;
    const target=clamp(time,0,Math.max(0,item.duration-.001));
    if(video.seeking||video.readyState<2||Math.abs(video.currentTime-target)>.0005)
      video.currentTime=target;
    await waitFor(video,['loadeddata','canplay','seeked','timeupdate'],()=>video.readyState>=2&&!video.seeking,signal);
    check(signal);
  }
  async function openFile(file,signal){
    const video=file.type.startsWith('video/')||/\.(mp4|mov|webm|m4v|ogv|avi|mkv|3gp)$/i.test(file.name);
    if(!file.size||(!video&&(!/^image\/(png|jpeg|webp|bmp|heic|heif|avif|gif)$/i.test(file.type)&&
       !/\.(png|jpe?g|webp|bmp|heic|heif|avif|gif)$/i.test(file.name))))throw mediaError();
    if(file.size>(video?512:40)*1024*1024)throw Error(tr('Za duży plik. Limit to ','File too large. Limit is ')+(video?'512':'40')+' MB.');
    const node=el(video?'video':'img');
    return decodeSource({node,video,name:file.name,url:URL.createObjectURL(file)},signal);
  }
  async function decodeSource(item,signal){
    const {node,video}=item;
    try{
      if(video){
        node.muted=true;node.defaultMuted=true;node.volume=0;
        node.playsInline=true;node.preload='auto';
        node.src=item.url;
        node.load();
        await waitFor(node,['loadedmetadata','durationchange','canplay'],()=>node.readyState>=1,signal);
        if(node.duration===Infinity){
          node.currentTime=1e9;
          await waitFor(node,['durationchange','seeked','timeupdate'],()=>Number.isFinite(node.duration),signal);
        }
        item.duration=node.duration;
        if(!Number.isFinite(item.duration)||item.duration<=0||!node.videoWidth)throw mediaError();
        await seek(item,0,signal);
        item.w=node.videoWidth;item.h=node.videoHeight;
      }else{
        node.src=item.url;
        await waitFor(node,['load'],()=>node.complete&&node.naturalWidth>0,signal);
        item.w=node.naturalWidth;item.h=node.naturalHeight;
      }
      if(!item.w||!item.h)throw mediaError();
      check(signal);
      return item;
    }catch(error){discard(item);throw error}
  }

  // The browser streams the source directly and only seeks to requested
  // frames. Cross-origin servers must explicitly allow canvas access.
  async function openDirect(url,start,signal){
    check(signal);
    const node=el('video');
    node.crossOrigin='anonymous';
    const name=url.pathname.split('/').pop().slice(0,120);
    const next=await decodeSource({node,video:true,name,url:url.href,start,fromLink:true},signal);
    if(signal.aborted||action||!youtubeStudio.visible){discard(next);return}
    fromTab(next);
  }

  function framing(){
    const w=turn%2?source.h:source.w,h=turn%2?source.w:source.h;
    const scale=64/(fit==='cover'?Math.min(w,h):Math.max(w,h))*number('mediaZoom')/100;
    const dx=Math.abs(w*scale-64)*.5,dy=Math.abs(h*scale-64)*.5;
    panX=clamp(panX,-dx,dx);
    panY=clamp(panY,-dy,dy);
    return {scale,dx,dy};
  }
  function capture(){
    const {scale}=framing();
    ctx.fillStyle='#000';ctx.fillRect(0,0,64,64);
    ctx.save();
    try{
      ctx.imageSmoothingEnabled=true;
      ctx.imageSmoothingQuality='high';
      ctx.translate(32+panX,32+panY);
      ctx.rotate(turn*Math.PI/2);
      const w=source.w*scale,h=source.h*scale;
      ctx.drawImage(source.node,-w/2,-h/2,w,h);
    }finally{ctx.restore()}
    const rgba=ctx.getImageData(0,0,64,64).data;
    const light=number('mediaLight')/100,contrast=number('mediaContrast')/100,sat=number('mediaSaturation')/100;
    const pixels=new Uint8ClampedArray(size);
    for(let i=0,k=0;i<rgba.length;i+=4,k+=3){
      const luma=rgba[i]*.2126+rgba[i+1]*.7152+rgba[i+2]*.0722;
      if(luma===0)continue;
      for(let j=0;j<3;j++){
        const color=luma+(rgba[i+j]-luma)*sat;
        pixels[k+j]=((color*light-128)*contrast)+128;
      }
    }
    return new Uint8Array(pixels.buffer);
  }
  function draw(bytes,frame){
    current=bytes;
    index=frame;
    drawRGB(display,bytes);
    $('mediaScrub').value=frame;
    output('mediaScrub',num(frame/rate(),2)+' / '+num(count()/rate(),2)+' s');
  }
  async function preview(){
    if(!source||action)return;
    const frame=index;
    seeking?.abort();
    seeking=null;
    if(cache){draw(cache[frame],frame);sync();return}
    const controller=new AbortController();
    seeking=controller;
    sync();
    try{
      if(source.video)await seek(source,begin()+frame/rate(),controller.signal);
      check(controller.signal);
      draw(capture(),frame);
    }catch(error){if(!controller.signal.aborted)failure(error)}
    finally{if(seeking===controller){seeking=null;sync()}}
  }
  function adjustLength(desired=number('mediaLength')){
    if(!source?.video)return;
    const fps=rate();
    const maxStart=Math.max(0,Math.floor((source.duration-1/fps)*20)/20);
    $('mediaStart').max=maxStart;
    $('mediaStart').disabled=maxStart===0;
    const available=Math.max(1,Math.floor((source.duration-begin())*fps+.0001));
    const max=Math.min(maxFrames,30*fps,available);
    $('mediaLength').max=max;
    $('mediaLength').value=clamp(Math.round(desired),1,max);
    $('mediaLength').disabled=max===1;
    $('mediaScrub').max=count()-1;
    $('mediaScrub').disabled=count()===1;
    if(number('mediaDuration')<count()/fps)$('mediaDuration').value=Math.ceil(count()/fps/5)*5;
  }
  function localize(){
    $('mediaDrop').hidden=!!source||youtubeStudio.visible;
    $('mediaLoaded').hidden=!source||youtubeStudio.visible;
    $('ytReview').hidden=!source?.fromTab||youtubeStudio.visible;
    if(!$('ytReview').hidden)put('ytSaveTip',source.samples&&source.videoId?
      tr('Wczytano ostatni klip z Projektów dla tego linku.','Opened the latest clip saved for this link in Designs.'):
      source.videoId?
      tr('Sprawdź podgląd. Po zapisaniu w Projektach ten sam link wczyta klip w tej przeglądarce.',
         'Check the preview. Save to Designs to reuse this link in this browser.'):
      tr('Sprawdź kadr poniżej, a następnie wyślij na zegar.','Check the crop below, then send it to the clock.'));
    if(youtubeStudio.visible){youtubeStudio.localize();sync();return}
    if(!source){sync();return}
    const video=source.video;
    $('mediaVideo').hidden=$('mediaTransport').hidden=!video;
    put('mediaName',source.name);
    put('mediaInfo',source.w+' × '+source.h+(video?' · '+timecode(source.duration):'')+' → 64 × 64');
    pressed($('mediaCover'),fit==='cover');
    pressed($('mediaContain'),fit==='contain');
    const {dx,dy}=framing();
    const movable=dx>.01||dy>.01;
    display.classList.toggle('movable',movable);
    put('mediaHint',movable?tr('Przeciągnij kadr, by go przesunąć.','Drag the image to reframe.'):
      tr('Powiększ, żeby przesunąć kadr.','Zoom in to move the crop.'));
    output('mediaZoom',num(number('mediaZoom')/100,2)+'×');
    for(const id of tones)output(id,number(id)+'%');
    output('mediaDuration',duration(number('mediaDuration')));
    if(video){
      output('mediaStart',timecode(begin()));
      output('mediaLength',num(count()/rate(),2)+' s');
      put('mediaSummary',count()+tr(' kl.',' frames')+' · '+num(count()*size/1048576,2)+' MiB · '+
        tr('Bez dźwięku','Silent')+' · '+tr('Maks. ','Max ')+num(Math.min(30,maxFrames/rate()),1)+' s');
    }
    label($('mediaPlay'),playing?tr('Pauza','Pause'):tr('Podgląd pętli','Preview loop'));
    sync();
  }
  function adjust(first=false){
    stopPlay();cache=null;
    if(first)index=0;
    localize();preview();
  }
  function reset(){
    fit='cover';turn=0;panX=panY=0;
    for(const id of ['mediaZoom',...tones])$(id).value=100;
  }
  const defaultSeconds=10;
  let clipLength=defaultSeconds;
  function useSource(next){
    discard(source);source=next;current=null;cache=null;index=0;
    reset();
    $('mediaStart').value=0;
    const sampled=next.samples||next.rasters;
    $('mediaFPS').value=next.video&&sampled?next.fps:15;
    $('mediaDuration').value=next.showFor||(next.video?defaultSeconds:30);
    clipLength=sampled?next.duration:defaultSeconds;
    if(next.start>0 && next.start<next.duration-1/rate()){
      $('mediaStart').max=next.duration;
      $('mediaStart').value=next.start;
    }
    adjustLength(rate()*clipLength);
    localize();
  }
  function choose(file,start=0,fromTab=false,videoId=null){
    if(!file||action)return;
    if(youtubeStudio.visible){youtubeStudio.hide();localize()}
    run(async signal=>{
      progress(tr('Otwieranie pliku','Opening file'));
      const next=await openFile(file,signal);
      if(signal.aborted){discard(next);return}
      if(next.video)next.start=start;
      next.fromTab=fromTab;next.videoId=videoId;
      useSource(next);
    });
  }
  $('pickMedia').onclick=$('replaceMedia').onclick=()=>$('mediaFile').click();
  function showYouTube(value){
    if(action||youtubeStudio.sharing)return;
    stopPlay();seeking?.abort();seeking=null;message();points.clear();
    youtubeStudio.show(value);
    localize();
    $('ytInput').focus();
  }
  $('openYouTube').onclick=$('replaceYouTube').onclick=()=>showYouTube();
  function fromTab(next){
    youtubeStudio.hide();
    next.fromTab=true;
    useSource(next);
    preview();
    display.focus({preventScroll:true});
    $('ytReview').scrollIntoView({block:'nearest'});
  }
  $('mediaFile').onchange=e=>{
    const file=e.target.files[0];e.target.value='';choose(file);
  };
  $('clearMedia').onclick=()=>{
    stop();seeking?.abort();seeking=null;discard(source);
    source=null;cache=current=null;message();localize();
    display.getContext('2d').clearRect(0,0,64,64);
    $('pickMedia').focus();
  };
  window.addEventListener('pagehide',e=>{
    stop();seeking?.abort();
    if(!e.persisted)discard(source);
  });
  const drop=$('mediaEditor');
  document.addEventListener('paste',e=>{
    if(drop.getClientRects().length===0 || action || youtubeStudio.sharing ||
       e.target.closest('input,textarea,[contenteditable],dialog') || $('modal').open)return;
    const text=e.clipboardData?.getData('text/plain')?.trim()||'';
    if(!/^https?:\/\//i.test(text)||text.length>2048)return;
    e.preventDefault();
    showYouTube(text);
  });
  drop.ondragover=e=>{e.preventDefault();drop.classList.add('receiving')};
  drop.ondragleave=e=>{if(!drop.contains(e.relatedTarget))drop.classList.remove('receiving')};
  drop.ondrop=e=>{
    e.preventDefault();drop.classList.remove('receiving');
    if(youtubeStudio.sharing)return;
    const file=e.dataTransfer.files[0];
    if(file){choose(file);return}
    const value=(e.dataTransfer.getData('text/uri-list')||e.dataTransfer.getData('text/plain')).trim();
    if(value && value.length<=2048)showYouTube(value);
  };
  $('mediaRotate').onclick=()=>{turn=(turn+1)%4;[panX,panY]=[-panY,panX];adjust()};
  $('mediaReset').onclick=()=>{reset();adjust()};
  for(const [id,value] of [['mediaCover','cover'],['mediaContain','contain']]){
    $(id).onclick=()=>{fit=value;panX=panY=0;$('mediaZoom').value=100;adjust()};
  }
  for(const id of ['mediaZoom',...tones])$(id).oninput=()=>adjust();
  $('mediaDuration').oninput=()=>output('mediaDuration',duration(number('mediaDuration')));
  $('mediaStart').oninput=$('mediaFPS').onchange=()=>{adjustLength(clipLength*rate());adjust(true)};
  $('mediaLength').oninput=()=>{clipLength=count()/rate();adjustLength();adjust(true)};
  $('mediaScrub').oninput=()=>{
    stopPlay();index=number('mediaScrub');
    preview();
  };
  const geometry=()=>{
    const [a,b]=points.values();
    return b?{x:(a.x+b.x)/2,y:(a.y+b.y)/2,d:Math.hypot(a.x-b.x,a.y-b.y)}:{...a,d:0};
  };
  display.onpointerdown=e=>{
    if(!source||action||e.button!==0||points.size>1)return;
    display.setPointerCapture(e.pointerId);
    points.set(e.pointerId,{x:e.clientX,y:e.clientY});
  };
  display.onpointermove=e=>{
    if(!points.has(e.pointerId)||action)return;
    const before=geometry();
    points.set(e.pointerId,{x:e.clientX,y:e.clientY});
    const after=geometry(),px=64/display.getBoundingClientRect().width;
    if(before.d>4&&after.d>4)$('mediaZoom').value=clamp(number('mediaZoom')*after.d/before.d,100,400);
    panX+=(after.x-before.x)*px;panY+=(after.y-before.y)*px;adjust();
  };
  display.onlostpointercapture=display.onpointerup=display.onpointercancel=e=>points.delete(e.pointerId);
  display.onkeydown=e=>{
    const move={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]}[e.key];
    if(!move||action)return;
    e.preventDefault();panX+=move[0];panY+=move[1];adjust();
  };
  $('copyToPixels').onclick=()=>{if(current)workshop.editRGB(current)};
  $('exportMedia').onclick=()=>display.toBlob(blob=>{if(blob)download(blob,'Clockpit-frame.png')},'image/png');

  // Sample only the selected interval. The very same RGB buffers are used
  // for the local loop and the transfer, even at non-integral frame periods.
  async function prepare(signal){
    if(cache)return cache;
    const frames=[],total=count(),step=1/rate(),start=begin();
    const label=tr('Przygotowuję klatki','Preparing frames');
    progress(label,0);
    for(let i=0;i<total;i++){
      if(source.video)await seek(source,start+i*step,signal);
      check(signal);
      frames.push(capture());
      progress(label,(i+1)/total);
      if(i%8===7)await new Promise(resolve=>setTimeout(resolve,0));
    }
    check(signal);
    cache=frames;
    draw(cache[index],index);
    return cache;
  }
  $('mediaPlay').onclick=()=>{
    if(playing){stopPlay();return}
    run(async signal=>{
      const frames=await prepare(signal);
      check(signal);
      const start=performance.now(),first=index,fps=rate();
      function animate(now){
        const i=(first+Math.floor(Math.max(0,now-start)*fps/1000))%frames.length;
        if(index!==i)draw(frames[i],i);
        playing=requestAnimationFrame(animate);
      }
      icon($('mediaPlay'),'pause');
      label($('mediaPlay'),tr('Pauza','Pause'));
      animate(start);
    });
  };
  $('mediaSend').onclick=()=>run(async signal=>{
    const frames=await prepare(signal);
    check(signal);
    const title=tr('Wysyłam na matrycę','Sending to clock');
    progress(title,0);
    const config={frames:frames.length,fps:rate(),duration:number('mediaDuration')};
    const {id,chunk}=await request('media/start',config,false,signal);
    if(!/^[a-f0-9]{32}$/.test(id)||!Number.isInteger(chunk)||chunk<1||chunk>8)
      throw Error(tr('Nieprawidłowa odpowiedź','Invalid upload response'));
    let shown=false;
    try{
      const key=new TextEncoder().encode(id);
      for(let offset=0;offset<frames.length;offset+=chunk){
        check(signal);
        const t=performance.now(),n=Math.min(chunk,frames.length-offset);
        const packet=new Uint8Array(34+size*n);
        packet.set(key);
        new DataView(packet.buffer).setUint16(32,offset);
        for(let i=0;i<n;i++)packet.set(frames[offset+i],34+size*i);
        const ack=await request('media/chunk',packet,false,signal);
        if(ack.received!==offset+n)throw Error(tr('Niepełny transfer','Incomplete transfer'));
        progress(title,ack.received/frames.length);
        // Leave headroom for preview and status traffic on the HTTPS relay.
        const pause=60-(performance.now()-t);
        if(pause>0&&ack.received<frames.length)await new Promise(resolve=>setTimeout(resolve,pause));
      }
      check(signal);
      action.committing=true;sync();
      progress(tr('Uruchamiam pokaz','Starting playback'));
      shown=await send({id},'media/finish');
      if(shown&&page==='studio'){
        go('home');
        toast(tr('Wysłano na matrycę','Sent to display'));
      }
    }finally{
      if(!shown)request('media/cancel',{id}).catch(()=>{});
    }
  });
  $('ytSend').onclick=()=>$('mediaSend').click();
  // Keep the small catalog separate so opening Designs never decodes every clip.
  // Saving is explicit. Only the converted frames and playback settings persist.
  const storageError=()=>Error(tr('Nie udało się otworzyć biblioteki. Sprawdź dostępne miejsce w przeglądarce.',
    'Could not access saved media. Check the available storage in this browser.'));
  function library(mode,work){
    return new Promise((resolve,reject)=>{
      if(!window.indexedDB){reject(storageError());return}
      const open=indexedDB.open('clockpitplus-media',1);
      open.onupgradeneeded=()=>{
        open.result.createObjectStore('catalog',{keyPath:'id',autoIncrement:true});
        open.result.createObjectStore('clips');
      };
      open.onerror=open.onblocked=()=>reject(storageError());
      open.onsuccess=()=>{
        const db=open.result,tx=db.transaction(['catalog','clips'],mode);
        let result;
        tx.oncomplete=()=>{db.close();resolve(result)};
        tx.onabort=()=>{db.close();reject(storageError())};
        work(tx.objectStore('catalog'),tx.objectStore('clips'),value=>{result=value});
      };
    });
  }
  $('mediaSave').onclick=()=>{
    stopPlay();
    const name=source.name.replace(/\.[^.]{1,6}$/,'').slice(0,32);
    nameDialog(tr('Zapisz w tej przeglądarce','Save in this browser'),name,chosen=>run(async signal=>{
      const frames=await prepare(signal);
      check(signal);
      progress(tr('Zapisuję na tym urządzeniu','Saving on this device'));
      action.committing=true;sync();
      const saved=await library('readwrite',(catalog,clips,done)=>{
        const total=catalog.count();
        total.onsuccess=()=>{
          if(total.result>=12){done(false);return}
          const item=catalog.add({name:chosen,thumb:frames[0],count:frames.length,fps:rate(),showFor:number('mediaDuration'),
            videoId:source.videoId||null});
          item.onsuccess=()=>{clips.add(frames,item.result);done(true)};
        };
      });
      if(!saved)throw Error(tr('Masz już 12 plików. Usuń jeden w Projektach.','Media library full. Remove one of the 12 files in Designs.'));
      toast(tr('Zapisano w Projektach','Saved to Designs'));
    }));
  };
  async function savedVideo(videoId){
    if(!videoId)return null;
    return library('readonly',(catalog,clips,done)=>{
      const request=catalog.getAll();
      request.onsuccess=()=>done(request.result.reverse().find(row=>row.videoId===videoId));
    });
  }
  async function reopen(row,stillWanted){
    const samples=await library('readonly',(catalog,clips,done)=>{
      const query=clips.get(row.id);
      query.onsuccess=()=>done(query.result);
    });
    if(!Array.isArray(samples)||!samples.length||samples.length!==row.count||samples.length>maxFrames||
       !samples.every(frame=>frame instanceof Uint8Array&&frame.length===size))throw storageError();
    if(!stillWanted()||action)return;
    closeModal();
    $('mediaMode').click();
    const node=canvas();
    drawRGB(node,samples[0]);
    message();
    useSource({...row,samples,node,w:64,h:64,video:row.count>1,duration:row.count/row.fps,
      fromTab:!!row.videoId});
    cache=samples;
    draw(samples[0],0);sync();
  }
  async function list(container){
    try{
      const items=await library('readonly',(catalog,clips,done)=>{
        const query=catalog.getAll();
        query.onsuccess=()=>done(query.result);
      });
      if(!container.isConnected)return;
      container.hidden=!items.length;
      container.replaceChildren();
      for(const row of items.reverse()){
        const preview=canvas(),text=el('span',row.name),entry=el('div',null,'row project');
        drawRGB(preview,row.thumb);
        text.append(el('small',row.count>1?num(row.count/row.fps,2)+' s · '+row.fps+' FPS':tr('Zdjęcie','Photo')));
        const load=button(null,async()=>{
          try{
            await reopen(row,()=>container.isConnected&&$('modal').open);
          }catch{load.textContent=tr('Nie udało się otworzyć pliku','Could not open file')}
        },'');
        load.append(preview,text);
        const remove=tool('trash',tr('Usuń projekt','Delete design'),()=>{
          const confirm=button(tr('Usuń','Delete'),async()=>{
            try{
              await library('readwrite',(catalog,clips)=>{catalog.delete(row.id);clips.delete(row.id)});
              $('projects').click();
            }catch{confirm.textContent=storageError().message}
          },'primary');
          modal(tr('Usunąć z biblioteki?','Delete from Designs?'),el('strong',row.name),confirm,
            button(tr('Wróć','Back'),()=>$('projects').click()));
        });
        entry.append(load,remove);
        container.append(entry);
      }
    }catch{container.textContent=storageError().message}
  }
  return {localize,sync,stop,list,choose,fromTab,savedVideo,reopen,openDirect};
})();
