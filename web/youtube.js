// YouTube opens in the user's browser. No player embeds, remote fetches,
// platform credentials or capture permissions pass through the device.
'use strict';
const youtubeStudio=(()=>{
  const box=$('youtubeEditor'),input=$('ytInput'),link=$('ytOpen'),feed=$('ytFeed');
  const surface=$('ytSurface'),selection=$('ytSelection');
  const supported=()=>window.isSecureContext && typeof navigator.mediaDevices?.getDisplayMedia==='function';
  const full=()=>({x:0,y:0,w:1,h:1});
  let session=null,recording=null,drag=null,region=full(),source=null;
  let opened=false,matched=null;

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
  function lookup(){
    source=destination(input.value);
    matched=null;
    $('ytSaved').hidden=true;
    const invalid=!source&&!!input.value.trim();
    input.setAttribute('aria-invalid',String(invalid));
    $('ytHint').classList.toggle('error',invalid);
    link.setAttribute('aria-disabled',String(!source));
    if(source)link.href=source.url.href;
    else link.removeAttribute('href');
    put('ytTitle',source?.query?tr('Szukaj w YouTube','Search on YouTube'):tr('Otwórz w YouTube','Open on YouTube'));
    $('ytHint').classList.toggle('ready',!!source?.id);
    const hint=invalid?tr('Wklej prawidłowy link do filmu YouTube lub wpisz hasło.','Enter a YouTube video link or a search term.'):
      source?.id?tr('✓ Rozpoznano link','✓ Video link recognized')+
        (source.time?' · '+tr('od ','start at ')+duration(source.time):'')+
        (supported()?tr('. Otwórz film, uruchom go i wróć tutaj.','. Open the video, press play, then come back here.'):
          tr('. Aby wysłać obraz na zegar, wybierz plik w kroku 2.','. Choose your file in step 2 to send it to the clock.')):
      source?.query?tr('Wyniki otworzą się w nowej karcie.','Results open in a new tab.'):
      tr('Możesz wkleić link do filmu, Shorts lub transmisji, również z czasem startu.',
        'Works with videos, Shorts, live streams and timestamped links.');
    put('ytHint',hint);
    steps();
    const wanted=source;
    if(source?.id)mediaStudio.savedVideo(source.id).then(row=>{
      if(source!==wanted||!row||box.hidden)return;
      matched=row;
      $('ytSaved').hidden=false;
      $('ytSaved').title=row.name;
      put('ytHint',tr('✓ W Projektach jest zapisany fragment ','✓ Saved in Designs · ')+row.name);
      steps();
    }).catch(()=>{});
  }
  function steps(){
    const first=!opened&&!matched&&(!source?.id||supported());
    link.parentElement.classList.toggle('current',first&&!matched);
    $('ytShare').parentElement.classList.toggle('current',!first&&!matched);
    $('ytShare').className=first||matched?'subtle':'primary';
    $('ytFileButton').className=supported()||matched?'subtle':'primary';
    put('ytNext',supported()?tr('Wybierz kartę z filmem','Share the video tab'):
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
    input.placeholder=tr('Wklej link lub wpisz hasło','Paste a link or type a topic');
    lookup();timing();
    $('ytShare').hidden=$('ytShareInfo').hidden=!supported();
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
  input.oninput=()=>{opened=false;message();lookup()};
  link.onclick=()=>{if(source){opened=true;steps()}};
  $('ytSaved').onclick=async()=>{
    const row=matched;
    if(!row)return;
    try{await mediaStudio.reopen(row,()=>matched===row&&!box.hidden&&!session)}
    catch(e){message(e.message)}
  };
  input.onkeydown=e=>{
    if(e.key==='Enter'&&!e.isComposing){e.preventDefault();lookup();if(source)link.click()}
  };
  $('ytFileButton').onclick=()=>$('ytFile').click();
  $('ytFile').onchange=e=>{
    const file=e.target.files[0];e.target.value='';
    if(file)mediaStudio.choose(file,source?.time||0,true,source?.id);
  };
  function show(value){
    box.hidden=false;opened=false;
    if(value!=null)input.value=value;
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
  $('ytShare').onclick=async()=>{
    if(!supported()||session)return;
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
      $('ytRecord').focus({preventScroll:true});
      $('ytActive').scrollIntoView({block:'nearest'});
    }catch(e){
      if(session!==current)return;
      release(e.name==='NotAllowedError'||e.name==='AbortError'?
        tr('Nie udostępniono karty. Możesz wybrać ją ponownie lub wczytać plik.',
          'No tab shared. Try again or choose a video file.'):
        tr('Nie udało się otworzyć podglądu. Wybierz własny plik wideo.',
          'Could not open the preview. Choose your own video file.'));
    }
  };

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
