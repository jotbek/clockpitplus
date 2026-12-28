// Link previews, video decoding and the tab picker run in this browser.
// Only the converted RGB frames are sent to the device on request.
'use strict';
const youtubeStudio=(()=>{
  const box=$('youtubeEditor'),input=$('ytInput'),link=$('ytOpen'),feed=$('ytFeed');
  const surface=$('ytSurface'),selection=$('ytSelection');
  const supported=()=>window.isSecureContext && typeof navigator.mediaDevices?.getDisplayMedia==='function';
  const full=()=>({x:0,y:0,w:1,h:1});
  let session=null,recording=null,drag=null,region=full(),source=null;
  let opened=false,matched=null,pending=null,autoNext=false;

  function seconds(text){
    if(!text)return 0;
    const value=text.toLowerCase(),parts=/^(?:(\d+)h)?(?:(\d+)m)?(?:(\d+)s?)?$/.exec(value);
    const n=parts?Number(parts[1]||0)*3600+Number(parts[2]||0)*60+Number(parts[3]||0):0;
    return Number.isSafeInteger(n)?n:0;
  }
  function destination(text){
    const value=text.trim();
    if(!value)return null;
    // Build every destination from scratch. Drop sharing IDs, playlists,
    // unrelated parameters and fragments instead of forwarding arbitrary URLs.
    const raw=value.match(/https?:\/\/[^\s]+/i)?.[0]||value;
    if(!/^(?:[a-z][\w+.-]*:|\/\/|(?:[\w.-]+\.)+[a-z]{2,}(?:[\/:?#]|$))/i.test(raw)){
      const url=new URL('https://www.youtube.com/results');
      url.searchParams.set('search_query',value);
      return {url,query:true};
    }
    try{
      const parsed=new URL(/^[a-z][\w+.-]*:/i.test(raw)?raw:'https://'+raw.replace(/^\/\//,''));
      if(!['http:','https:'].includes(parsed.protocol)||parsed.username||parsed.password||parsed.port)return null;
      const host=parsed.hostname,path=parsed.pathname.replace(/\/$/,'');
      const yt=['www.youtube.com','youtube.com','m.youtube.com','music.youtube.com'].includes(host);
      const short=['youtu.be','www.youtu.be'].includes(host);
      const embed=['www.youtube-nocookie.com','youtube-nocookie.com'].includes(host);
      // The authorized file stays in the user's browser. A page URL is not
      // a media URL. Do not treat platform watch pages as linked files.
      if(!yt&&!short&&!embed&&parsed.protocol==='https:'&&/\.(mp4|webm|m4v|mov)$/i.test(parsed.pathname)&&
          /^[a-z0-9][a-z0-9.-]*\.[a-z]{2,}$/.test(host)&&parsed.origin!==location.origin&&
          !/(^|\.)(localhost|local|internal|home|invalid|youtube\.com|youtu\.be|youtube-nocookie\.com|googlevideo\.com)$/.test(host)){
        const time=seconds(parsed.searchParams.get('t')||new URLSearchParams(parsed.hash.slice(1)).get('t'));
        parsed.hash='';
        return {url:parsed,direct:true,time};
      }
      let id;
      if(short)id=path.slice(1);
      else if(yt&&path==='/watch')id=parsed.searchParams.get('v');
      else if(yt||embed)id=path.match(/^\/(?:shorts|embed|live|v)\/([^/]+)$/)?.[1];
      if(!/^[a-zA-Z0-9_-]{11}$/.test(id||''))return null;
      const time=seconds(parsed.searchParams.get('t')||parsed.searchParams.get('start')||
        new URLSearchParams(parsed.hash.slice(1)).get('t'));
      const url=new URL('https://www.youtube.com/watch');
      url.searchParams.set('v',id);
      if(time)url.searchParams.set('t',time+'s');
      return {url,id,time};
    }catch{return null}
  }
  function cancelLookup(){
    if(!pending)return;
    clearTimeout(pending.timer);
    pending.controller.abort();
    pending=null;
  }
  function videoHint(ready){
    const time=source.time?' · '+tr('od ','start at ')+duration(source.time):'';
    const title=ready?tr('Podgląd YouTube','YouTube preview'):tr('Rozpoznano link','Video link recognized');
    return title+time+tr('. YouTube udostępnia miniaturę. Aby wczytać 10 sekund filmu, użyj własnego źródła poniżej.',
      '. YouTube provides a thumbnail. To load 10 seconds of video, use your own source below.');
  }
  async function resolveLink(wanted,automatic,job){
    const {signal}=job.controller;
    const valid=()=>!signal.aborted&&pending===job&&source===wanted&&!box.hidden&&!session;
    if(!valid())return;
    if(wanted.direct){
      try{
        await mediaStudio.openDirect(wanted.url,wanted.time,signal);
      }catch{
        if(!valid())return;
        $('ytRetry').hidden=false;
        $('ytHint').classList.add('error');
        $('ytHint').classList.remove('ready');
        put('ytHint',tr('Nie można odczytać tego filmu. Potrzebny jest bezpośredni adres HTTPS do MP4 lub WebM z dostępem CORS. Możesz też wybrać plik.',
          'Could not read the video. Use an HTTPS link to an MP4 or WebM file that allows cross-origin access, or choose a file.'));
      }
      return;
    }
    const row=await mediaStudio.savedVideo(wanted.id).catch(()=>null);
    if(!valid())return;
    if(row){
      matched=row;
      $('ytSaved').title=row.name;
      $('ytSaved').hidden=false;
      put('ytHint',tr('✓ W Projektach jest zapisany fragment ','✓ Saved in Designs · ')+row.name);
      steps();
      if(automatic){
        try{await mediaStudio.reopen(row,valid)}
        catch(e){if(valid())message(e.message)}
      }
      return;
    }
    // Ask only for public metadata. Never use HTML or URLs from oEmbed.
    const endpoint=new URL('https://www.youtube.com/oembed');
    endpoint.searchParams.set('url','https://www.youtube.com/watch?v='+wanted.id);
    endpoint.searchParams.set('format','json');
    job.timer=setTimeout(()=>{
      if(!valid())return;
      put('ytHint',videoHint(false));
      cancelLookup();
    },7000);
    try{
      const response=await fetch(endpoint,{signal,credentials:'omit',referrerPolicy:'no-referrer',redirect:'error'});
      if(!response.ok)throw Error();
      const info=await response.json();
      if(!valid())return;
      if(typeof info.title!=='string'||!info.title.trim())throw Error();
      put('ytName',info.title.slice(0,200));
      put('ytAuthor',typeof info.author_name==='string'?info.author_name.slice(0,120):'');
      const poster=$('ytThumb');
      poster.hidden=false;
      poster.onerror=()=>{poster.hidden=true};
      poster.src='https://i.ytimg.com/vi/'+wanted.id+'/mqdefault.jpg';
      $('ytCard').href=wanted.url.href;
      $('ytCard').hidden=false;
      put('ytHint',videoHint(true));
    }catch{
      if(valid())put('ytHint',tr('Podgląd YouTube jest niedostępny. Sprawdź link lub wybierz swój plik.',
        'YouTube preview unavailable. Check the link or choose your own file.'));
    }finally{clearTimeout(job.timer)}
  }
  function lookup(automatic=false){
    cancelLookup();
    source=destination(input.value);
    matched=null;
    $('ytSaved').hidden=$('ytRetry').hidden=$('ytCard').hidden=true;
    $('ytThumb').removeAttribute('src');
    $('ytCard').removeAttribute('href');
    const invalid=!source&&!!input.value.trim();
    input.setAttribute('aria-invalid',String(invalid));
    $('ytHint').classList.toggle('error',invalid);
    $('ytHint').classList.toggle('ready',!!(source?.id||source?.direct));
    link.hidden=!!source?.direct;
    link.setAttribute('aria-disabled',String(!source));
    if(source&&!source.direct)link.href=source.url.href;
    else link.removeAttribute('href');
    put('ytTitle',source?.query?tr('Szukaj w YouTube','Search on YouTube'):tr('Otwórz w YouTube','Open on YouTube'));
    let hint=tr('Link HTTPS do MP4 lub WebM wczyta 10 sekund filmu. Link YouTube otworzy podgląd lub zapisany klip.',
      'An HTTPS link to MP4 or WebM loads 10 seconds. A YouTube link opens a preview or a saved clip.');
    if(invalid)hint=tr('Wklej prawidłowy link do filmu YouTube, MP4 lub WebM.','Enter a valid YouTube, MP4 or WebM link.');
    else if(source?.query)hint=tr('Wyniki otworzą się w nowej karcie.','Results open in a new tab.');
    else if(source?.id)hint=tr('✓ Rozpoznano link · Wczytuję podgląd…','✓ Video link recognized · Loading preview…');
    else if(source?.direct){
      hint=automatic?tr('Wczytuję 10 sekund filmu…','Loading 10 seconds of video…'):
        tr('Bezpośredni link do filmu.','Direct video link.');
      $('ytRetry').hidden=automatic;
    }
    put('ytHint',hint);
    steps();
    if((source?.id||source?.direct&&automatic)&&!box.hidden&&!session){
      const job=pending={controller:new AbortController()};
      const wanted=source;
      job.timer=setTimeout(()=>resolveLink(wanted,automatic,job),automatic?380:100);
    }
  }
  function steps(){
    const first=!opened&&!matched&&(!source?.id||supported());
    link.parentElement.classList.toggle('current',first&&!matched);
    $('ytShare').parentElement.classList.toggle('current',!first&&!matched);
    $('ytQuick').className=first||matched?'subtle':'primary';
    $('ytShare').className='subtle';
    $('ytFileButton').className=supported()||matched?'subtle':'primary';
    put('ytNext',supported()?tr('Wczytaj obraz z karty lub pliku','Load from a tab or file'):
      tr('Wybierz film z galerii','Choose from your gallery'));
  }
  function message(text=''){
    put('ytMessage',text);
    $('ytMessage').hidden=!text;
  }
  function timing(){
    const fps=Number($('ytFPS').value);
    $('ytSeconds').max=Math.min(30,Math.floor(300/fps));
    const length=Number($('ytSeconds').value);
    slider($('ytSeconds'));
    put('ytLength',length+' s');
    $('ytSeconds').setAttribute('aria-valuetext',length+' s');
    put('ytCount',length*fps+tr(' kl. · Bez dźwięku. Podczas nagrywania zostań w Studio.',
      ' frames · Video only. Keep Studio visible while capturing.'));
    return {fps,total:length*fps};
  }
  function localize(){
    input.placeholder=tr('YouTube, MP4, WebM lub hasło','YouTube, MP4, WebM or search');
    lookup(autoNext);autoNext=false;timing();
    $('ytQuick').hidden=$('ytShare').hidden=$('ytShareInfo').hidden=!supported();
    $('ytNoShare').hidden=supported();
  }
  function sync(){
    const ready=!!session?.ready;
    $('ytSteps').hidden=ready;
    $('ytActive').hidden=!ready;
    $('ytSteps').inert=!!session;
    $('ytSettings').hidden=!!recording;
    $('ytRecording').hidden=!recording;
    $('ytStage').inert=!!recording;
    mediaStudio.sync();
  }
  function setArea(next){
    region=next;
    const {x,y,w,h}=next;
    selection.hidden=w===1&&h===1;
    Object.assign(selection.style,{left:x*100+'%',top:y*100+'%',width:w*100+'%',height:h*100+'%'});
    $('ytReset').disabled=selection.hidden;
  }
  function position(e){
    const r=surface.getBoundingClientRect();
    const clamp=n=>Math.min(1,Math.max(0,n));
    return {x:clamp((e.clientX-r.left)/r.width),y:clamp((e.clientY-r.top)/r.height)};
  }
  feed.onresize=()=>{
    if(!feed.videoWidth||!feed.videoHeight)return;
    surface.style.width='min(100%, '+60*feed.videoWidth/feed.videoHeight+'svh)';
    if(!recording){drag=null;setArea(full())}
  };
  surface.onpointerdown=e=>{
    if(!session?.ready||recording||drag||e.button!==0)return;
    surface.setPointerCapture(e.pointerId);
    drag={...position(e),id:e.pointerId,previous:region};
  };
  surface.onpointermove=e=>{
    if(drag?.id!==e.pointerId)return;
    const p=position(e);
    setArea({x:Math.min(drag.x,p.x),y:Math.min(drag.y,p.y),
      w:Math.abs(p.x-drag.x),h:Math.abs(p.y-drag.y)});
  };
  surface.onpointerup=surface.onlostpointercapture=surface.onpointercancel=e=>{
    if(drag?.id!==e.pointerId)return;
    if(region.w*feed.videoWidth<16||region.h*feed.videoHeight<16||e.type==='pointercancel')setArea(drag.previous);
    drag=null;
  };
  $('ytReset').onclick=()=>setArea(full());
  $('ytFPS').onchange=$('ytSeconds').oninput=timing;
  input.oninput=()=>{opened=false;message();lookup(true)};
  $('ytRetry').onclick=()=>lookup(true);
  $('ytCard').onclick=link.onclick=()=>{if(source){opened=true;steps()}};
  $('ytSaved').onclick=async()=>{
    const row=matched;
    if(!row)return;
    try{await mediaStudio.reopen(row,()=>matched===row&&!box.hidden&&!session)}
    catch(e){message(e.message)}
  };
  input.onkeydown=e=>{
    if(e.key==='Enter'&&!e.isComposing){
      e.preventDefault();
      if(source?.query)link.click();
      else if(source)lookup(true);
    }
  };
  $('ytFileButton').onclick=()=>{cancelLookup();if(source?.direct)$('ytRetry').hidden=false;$('ytFile').click()};
  $('ytFile').onchange=e=>{
    const file=e.target.files[0];e.target.value='';
    if(file)mediaStudio.choose(file,source?.time||0,true,source?.id);
  };
  function show(value){
    box.hidden=false;opened=false;
    autoNext=value!=null;
    if(autoNext)input.value=value;
    message();sync();
  }
  function discard(){
    clearTimeout(recording?.timer);
    recording=null;
  }
  function release(text=''){
    const old=session;
    session=null;drag=null;
    clearTimeout(old?.timeout);
    discard();
    old?.stream?.getTracks().forEach(track=>track.stop());
    feed.pause();feed.srcObject=null;
    setArea(full());
    message(text);sync();
  }
  function hide(){
    box.hidden=true;
    cancelLookup();
    release();
  }
  $('ytStop').onclick=()=>release();
  $('ytClose').onclick=()=>{
    hide();mediaStudio.localize();
    ($('mediaLoaded').hidden?$('openYouTube'):$('replaceYouTube')).focus();
  };
  function previewTimeout(current){
    clearTimeout(current.timeout);
    current.timeout=setTimeout(()=>{
      if(session===current)release(tr('Minął czas podglądu. Wybierz kartę ponownie.','Preview timed out. Share the tab again.'));
    },120000);
  }
  $('ytQuick').onclick=()=>share(true);
  $('ytShare').onclick=()=>share(false);
  async function share(instant){
    if(!supported()||session)return;
    cancelLookup();
    const current=session={};
    const options={
      video:{displaySurface:'browser',cursor:'never',frameRate:{ideal:30,max:30}},
      audio:false,selfBrowserSurface:'exclude',monitorTypeSurfaces:'exclude',surfaceSwitching:'exclude'
    };
    message(tr('Wybierz kartę z filmem w oknie przeglądarki.','Choose the video tab in the browser picker.'));
    sync();
    try{
      if(window.CaptureController)options.controller=new CaptureController();
      const stream=await navigator.mediaDevices.getDisplayMedia(options);
      if(session!==current){stream.getTracks().forEach(track=>track.stop());return}
      current.stream=stream;
      const track=stream.getVideoTracks()[0];
      if(!track||track.getSettings().displaySurface!=='browser'||stream.getAudioTracks().length){
        release(tr('Wybierz tylko kartę przeglądarki, bez dźwięku. Spróbuj w Chrome lub Edge.',
          'Select a browser tab with audio off. Try Chrome or Edge.'));
        return;
      }
      try{options.controller?.setFocusBehavior('no-focus-change')}catch{}
      track.onended=()=>{
        if(session===current)release(tr('Udostępnianie zakończone.','Tab sharing ended.'));
      };
      previewTimeout(current);
      feed.srcObject=stream;
      await feed.play();
      if(session!==current)return;
      if(!feed.videoWidth||!feed.videoHeight||track.readyState==='ended')throw Error('No video');
      current.ready=true;setArea(full());message();sync();
      if(instant){
        $('ytFPS').value='15';$('ytSeconds').value='10';
        timing();
        capture(false);
      }else $('ytRecord').focus({preventScroll:true});
      $('ytActive').scrollIntoView({block:'nearest'});
    }catch(e){
      if(session!==current)return;
      release(e.name==='NotAllowedError'||e.name==='AbortError'?
        tr('Nie udostępniono karty. Możesz wybrać ją ponownie lub wczytać plik.',
          'No tab shared. Try again or choose a video file.'):
        tr('Nie udało się otworzyć podglądu. Wybierz własny plik wideo.',
          'Could not open the preview. Choose your own video file.'));
    }
  }

  // Keep the editable crop in memory only. Limit each raster to 192²
  // pixels so even a 300-frame capture fits in 42.2 MiB of RGBA data.
  function finish(){
    const job=recording;
    if(!job||!job.frames.length)return;
    const {node,frames,fps,lit}=job;
    if(!lit){
      release(tr('Brak widocznego obrazu. Spróbuj wczytać własny plik.',
        'No visible picture. Try your own video file.'));
      return;
    }
    const name=source?.id?'YouTube · '+source.id:tr('Nagranie karty','Tab capture');
    const length=frames.length;
    node.getContext('2d').putImageData(frames[0],0,0);
    mediaStudio.fromTab({name,node,w:node.width,h:node.height,rasters:frames,
      fps,duration:length/fps,video:length>1,videoId:source?.id});
  }
  function take(job){
    if(job!==recording)return;
    if(document.hidden||feed.readyState<2||feed.videoWidth!==job.width||feed.videoHeight!==job.height){
      release(tr('Obraz uległ zmianie. Udostępnij kartę ponownie i zostaw Studio na wierzchu.',
        'The source changed. Share the tab again and keep Studio visible.'));
      return;
    }
    const {ctx,node,frames,total,fps}=job;
    try{
      ctx.drawImage(feed,...job.crop,0,0,node.width,node.height);
      const frame=ctx.getImageData(0,0,node.width,node.height);
      frames.push(frame);
      if(!job.lit)job.lit=frame.data.some((v,i)=>i%4!==3 && v>0);
    }catch{
      release(tr('Nie można odczytać obrazu. Wybierz własny plik wideo.',
        'Could not read the picture. Choose your own video file.'));
      return;
    }
    $('ytProgress').value=frames.length;
    put('ytTime',num(frames.length/fps,1)+' / '+num(total/fps,1)+' s');
    if(frames.length>=total){finish();return}
    const delay=job.start+frames.length*1000/fps-performance.now();
    job.timer=setTimeout(()=>take(job),Math.max(1,delay));
  }
  function capture(still){
    if(!session?.ready||recording||drag)return;
    previewTimeout(session);
    const {fps,total}=timing();
    const width=feed.videoWidth,height=feed.videoHeight;
    const w=region.w*width,h=region.h*height;
    if(w<1||h<1)return;
    const scale=Math.min(1,320/w,320/h,192/Math.sqrt(w*h));
    const node=el('canvas');
    node.width=Math.max(1,Math.floor(w*scale));node.height=Math.max(1,Math.floor(h*scale));
    const ctx=node.getContext('2d',{alpha:false,willReadFrequently:true});
    ctx.imageSmoothingQuality='high';
    recording={frames:[],ctx,node,total:still?1:total,fps,width,height,start:performance.now(),
      crop:[region.x*width,region.y*height,w,h]};
    $('ytProgress').max=recording.total;
    $('ytProgress').value=0;
    message();sync();
    take(recording);
  }
  $('ytRecord').onclick=()=>capture(false);
  $('ytStill').onclick=()=>capture(true);
  $('ytFinish').onclick=finish;
  $('ytCancel').onclick=()=>{discard();sync()};
  function background(){
    // Opening the source tab may hide Studio. Never record in the background.
    if(recording)release(tr('Nagrywanie przerwane po ukryciu Studio.','Capture stopped when Studio was hidden.'));
  }
  return {show,hide,localize,background,get visible(){return !box.hidden},get sharing(){return !!session}};
})();
