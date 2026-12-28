'use strict';

// Private game controller. The game and saves live on the Pi. This tab
// receives only pictures and short batches of stereo sound effects.
(()=>{
  const dialog=$('gamePad'),view=$('gameView'),ctx=view.getContext('2d',{alpha:false});
  const stick=$('gameStick'),thumb=$('gameThumb'),buttons=[...dialog.querySelectorAll('[data-pad]')];
  const touches=new Map(),keyboard=new Map();
  const keys={
    ArrowUp:4,KeyW:4,ArrowDown:5,KeyS:5,ArrowLeft:6,ArrowRight:7,
    KeyA:10,KeyD:11,KeyE:8,Enter:8,Space:9,ControlLeft:9,ControlRight:9,
    ShiftLeft:1,ShiftRight:1,KeyM:2,Escape:3,KeyQ:12,KeyR:13,KeyX:15
  };
  let owner=null,stickId=null,latched=false,speaker=null,wakeLock=null;
  let quality=get('gamePicture',1),audible=get('gameAudio',true);
  let tone=get('gameLedTone',0);
  if(![0,1,2].includes(tone))tone=0;
  if(![0,1,2].includes(quality))quality=1;
  let image=null,anim=0,due=0,frames=[];
  const now=()=>performance.now();

  function soundUI(){
    const playing=audible&&speaker?.ctx.state==='running';
    pressed($('gameSound'),playing);
    put('gameSound',playing?tr('Dźwięk','Sound on'):tr('Wyciszony','Muted'));
    label($('gameSound'),playing?tr('Wycisz dźwięk gry','Mute game audio'):tr('Włącz dźwięk gry','Enable game audio'));
  }
  function flushAudio(){
    if(!speaker)return;
    for(const node of speaker.queue){try{node.stop()}catch{}}
    speaker.queue.clear();speaker.until=0;
  }
  // Start/resume from a physical user gesture. The phone needs no microphone.
  function enableAudio(){
    if(!audible){flushAudio();soundUI();return}
    try{
      if(!speaker){
        const Audio=window.AudioContext||window.webkitAudioContext;
        const ac=new Audio({latencyHint:'interactive'});
        speaker={ctx:ac,queue:new Set(),until:0};
        ac.onstatechange=soundUI;
      }
      speaker.ctx.resume().then(soundUI,soundUI);
    }catch{audible=false}
    soundUI();
  }
  function enqueueAudio(samples,rate){
    if(!audible||!speaker||speaker.ctx.state!=='running'||!samples.length)return;
    const {ctx:ac,queue}=speaker;
    if(speaker.until>ac.currentTime+.28)flushAudio();
    const length=samples.length/2,buffer=ac.createBuffer(2,length,rate);
    const l=buffer.getChannelData(0),r=buffer.getChannelData(1);
    for(let i=0;i<length;i++){
      l[i]=samples[2*i]/32768;r[i]=samples[2*i+1]/32768;
    }
    const source=ac.createBufferSource();
    source.buffer=buffer;source.connect(ac.destination);
    source.onended=()=>queue.delete(source);
    if(speaker.until<ac.currentTime+.002)speaker.until=ac.currentTime+.064;
    source.start(speaker.until);queue.add(source);
    speaker.until+=buffer.duration;
  }
  function clearImages(){
    cancelAnimationFrame(anim);
    frames=[];due=anim=0;
  }
  function paintGame(t){
    anim=0;
    if(!owner||owner.paused||!frames.length)return;
    if(t>=due){
      const f=frames.shift();
      if(view.width!==f.w||view.height!==f.h||!image){
        view.width=f.w;view.height=f.h;
        image=ctx.createImageData(f.w,f.h);
      }
      const rgba=new Uint32Array(image.data.buffer);
      for(let i=0;i<rgba.length;i++)rgba[i]=f.palette[f.pixels[i]];
      ctx.putImageData(image,0,0);
      due=Math.max(t,due+1000/owner.fps);
    }
    if(frames.length)anim=requestAnimationFrame(paintGame);
  }
  function showMessage(s){
    $('gameMessage').hidden=!s;
    put('gameMessage',s);
  }
  function describe(s){
    if(owner!==s)return;
    const ready=s.cursor>0;
    $('gameStatus').classList.toggle('ready',ready&&!s.paused&&!s.errors);
    put('gameStatus',s.errors?tr('Ponowne łączenie…','Reconnecting…'):!ready?tr('Uruchamianie…','Starting…'):
        s.paused?tr('Pauza','Paused'):s.fps+' FPS · '+s.rtt+' ms');
    showMessage(!ready?tr('Wczytywanie gry…','Loading game…'):s.paused?
        tr('Pauza · naciśnij ▶','Paused · press ▶'):!quality?
        tr('Obraz na matrycy 64 × 64','Playing on the 64 × 64 display'):'');
    put('gameQuality',[tr('Tylko LED','LED only'),tr('Płynny','Smooth'),tr('Szczegóły','Detail')][quality]);
    label($('gameQuality'),tr('Zmień jakość podglądu','Change preview quality'));
    put('gameTone','LED · '+[tr('Kontrast','Contrast'),tr('Jasny','Bright'),tr('Oryginał','Original')][tone]);
    label($('gameTone'),tr('Zmień kontrast matrycy','Change LED contrast'));
    icon($('gamePause'),s.paused?'play':'pause');
    label($('gamePause'),s.paused?tr('Wznów','Resume'):tr('Pauza','Pause'));
    $('gamePause').disabled=!ready;
    $('gameView').hidden=quality===0;
  }
  function unpack(s,buffer,mode){
    if(buffer.byteLength<16)throw Error('Missing game data');
    const header=new DataView(buffer);
    const word=i=>header.getUint16(i,true);
    const cursor=header.getUint32(4,true),n=word(8),count=word(10),w=word(12),h=word(14);
    if(word(0)!==0x5043||!((w===160&&h===100)||(w===320&&h===200))||
       count>4||buffer.byteLength!==16+4*n+count*(512+w*h))throw Error('Invalid game data');
    if(mode!==quality||s.paused)return;
    if(word(2)){clearImages();flushAudio()}
    s.cursor=cursor;
    if(n)enqueueAudio(new Int16Array(buffer,16,n*2),s.rate);
    let offset=16+4*n;
    for(let j=0;j<count;j++){
      const table=new Uint16Array(buffer,offset,256),palette=new Uint32Array(256);
      for(let i=0;i<256;i++){
        const c=table[i],red=c>>11,green=(c>>5)&63,blue=c&31;
        palette[i]=0xff000000|((blue<<3|blue>>2)<<16)|((green<<2|green>>4)<<8)|(red<<3|red>>2);
      }
      offset+=512;
      frames.push({w,h,palette,pixels:new Uint8Array(buffer,offset,w*h)});
      offset+=w*h;
    }
    if(frames.length>4)frames.splice(0,frames.length-3);
    if(frames.length&&!anim)anim=requestAnimationFrame(paintGame);
  }
  function post(body,signal,keepalive=false){
    return fetch('api/game?deflate=1',{method:'POST',credentials:'same-origin',cache:'no-store',
      headers:{'Content-Type':'application/json'},body:JSON.stringify(body),signal,keepalive});
  }
  function payload(s,op){
    const body={op,id:s.id,seq:++s.seq,held:s.held,pressed:s.pressed,paused:s.paused,tone};
    s.pressed=0;
    return body;
  }
  // An input edge need not wait for a large video response. Budget fewer
  // than 22 requests/s including the normal polls on the authenticated relay.
  function expedite(s,force=false){
    if(!s.id||owner!==s)return;
    const t=now();
    if(!force&&(t-s.fast<125||t>=s.next-12))return;
    s.fast=t;
    const body=payload(s,'input');
    post(body,s.abort.signal).then(r=>{
      if(r.status===409&&owner===s)leave(s,tr('Gra zakończona','Game ended'));
    }).catch(()=>{if(s.seq===body.seq)s.pressed|=body.pressed});
  }
  async function pump(s){
    if(owner!==s||document.hidden||s.fetching)return;
    clearTimeout(s.timer);
    s.fetching=true;
    const start=now(),mode=quality;
    const period=s.paused?230:78;
    s.next=start+period;
    const timeout=setTimeout(()=>s.abort.abort(),2400);
    const body={...payload(s,'sync'),after:s.cursor,quality:mode,sound:audible&&!s.paused};
    try{
      const response=await post(body,s.abort.signal);
      if(owner!==s)return;
      if(response.status===409)return leave(s,s.cursor?tr('Gra zakończona','Game ended'):
          tr('Nie udało się uruchomić gry.','Could not start the game.'));
      if(!response.ok)throw Error('Controller disconnected');
      const buffer=await response.arrayBuffer();
      if(owner!==s)return;
      const fps=Number(response.headers.get('X-Game-Fps'));
      if(fps>=20&&fps<=72)s.fps=fps;
      s.rtt=Math.round(now()-start);
      s.errors=0;
      unpack(s,buffer,mode);
      describe(s);
    }catch{
      if(owner!==s)return;
      if(s.abort.signal.aborted)s.abort=new AbortController();
      if(++s.errors>=5)return leave(s,tr('Utracono połączenie z grą.','Lost game connection.'));
      clearInput(s);flushAudio();clearImages();
      describe(s);
    }finally{
      clearTimeout(timeout);
      s.fetching=false;
      if(owner===s&&!document.hidden)
        s.timer=setTimeout(()=>pump(s),s.errors?260:Math.max(3,s.next-now()));
    }
  }
  function update(s){
    let bits=latched?2:0;
    for(const mask of touches.values())bits|=mask;
    for(const mask of keyboard.values())bits|=mask;
    if(s.paused)bits=0;
    s.pressed|=bits&~s.held;
    const changed=bits!==s.held;
    s.held=bits;
    for(const button of buttons)button.dataset.down=String(!!(bits&(1<<Number(button.dataset.pad))));
    pressed($('gameRun'),!!(bits&2));
    if(changed)expedite(s);
  }
  function centerStick(){
    stickId=null;thumb.style.transform='';stick.dataset.down='false';
  }
  function clearInput(s){
    touches.clear();keyboard.clear();latched=false;centerStick();
    s.held=s.pressed=0;update(s);
  }
  function steer(e){
    if(!owner||owner.paused||stickId!==e.pointerId)return;
    const r=stick.getBoundingClientRect();
    let x=(e.clientX-r.left)/r.width*2-1,y=(e.clientY-r.top)/r.height*2-1;
    const length=Math.hypot(x,y);
    let bits=0;
    if(length>.18){
      if(Math.abs(x)>length*.38)bits|=1<<(x<0?6:7);
      if(Math.abs(y)>length*.38)bits|=1<<(y<0?4:5);
    }
    const scale=53/Math.max(1,length);
    thumb.style.transform='translate('+x*scale+'%,'+y*scale+'%)';
    touches.set(e.pointerId,bits);update(owner);
  }
  stick.onpointermove=steer;
  for(const node of [...buttons,stick]){
    node.onpointerdown=e=>{
      if(!owner||owner.paused||e.button!==0||(node===stick&&stickId!==null))return;
      e.preventDefault();node.setPointerCapture(e.pointerId);
      if(node===stick){stickId=e.pointerId;stick.dataset.down='true';steer(e)}
      else {touches.set(e.pointerId,1<<Number(node.dataset.pad));update(owner)}
    };
    node.onpointerup=node.onpointercancel=node.onlostpointercapture=e=>{
      if(!owner||!touches.delete(e.pointerId))return;
      if(e.pointerId===stickId)centerStick();
      update(owner);
    };
    if(node!==stick)node.onclick=e=>{
      if(e.detail||!owner||owner.paused||e.pointerType)return;
      owner.pressed|=1<<Number(node.dataset.pad);
      expedite(owner);
    };
  }
  dialog.oncontextmenu=e=>e.preventDefault();
  dialog.oncancel=e=>{e.preventDefault();pause(owner,true)};
  const onKey=e=>{
    const s=owner;
    if(!s||e.metaKey||e.altKey)return;
    if(e.code==='KeyP'){
      e.preventDefault();
      if(e.type==='keydown'&&!e.repeat)pause(s,!s.paused);
      return;
    }
    if(!Object.hasOwn(keys,e.code)||s.paused)return;
    e.preventDefault();
    if(e.type==='keydown')keyboard.set(e.code,1<<keys[e.code]);
    else keyboard.delete(e.code);
    update(s);
  };
  document.addEventListener('keydown',onKey,true);
  document.addEventListener('keyup',onKey,true);
  function pause(s,on){
    if(!s||!s.id||!s.cursor||s.paused===on)return;
    clearInput(s);flushAudio();clearImages();
    s.paused=on;
    if(!on)enableAudio();
    describe(s);expedite(s,true);pump(s);
  }
  $('gameRun').onclick=()=>{if(owner&&!owner.paused){latched=!latched;update(owner)}};
  $('gamePause').onclick=()=>{if(owner)pause(owner,!owner.paused)};
  $('gameTone').onclick=()=>{
    if(!owner)return;
    tone=(tone+1)%3;save('gameLedTone',tone);describe(owner);expedite(owner);
  };
  $('gameQuality').onclick=()=>{
    if(!owner)return;
    quality=(quality+1)%3;save('gamePicture',quality);clearImages();
    describe(owner);
  };
  $('gameSound').onclick=()=>{
    audible=!audible;save('gameAudio',audible);enableAudio();
  };
  $('gameExit').onclick=()=>leave(owner);
  $('gameFull').hidden=!document.fullscreenEnabled;
  $('gameFull').onclick=async()=>{
    try{
      if(document.fullscreenElement)await document.exitFullscreen();
      else await dialog.querySelector('.gameLayout').requestFullscreen({navigationUI:'hide'});
    }catch{ /* The dialog already covers the viewport on mobile Safari. */ }
  };
  async function keepAwake(s){
    if(!navigator.wakeLock)return;
    try{
      const lock=await navigator.wakeLock.request('screen');
      if(owner===s)wakeLock=lock;
      else await lock.release();
    }catch{ /* The browser decides whether a wake lock is allowed. */ }
  }
  async function leave(s,reason){
    if(!s||owner!==s)return;
    owner=null;
    clearTimeout(s.timer);s.abort.abort();
    clearInput(s);clearImages();flushAudio();
    if(speaker){
      const ac=speaker.ctx;
      speaker=null;ac.onstatechange=null;
      ac.close().catch(()=>{});
    }
    wakeLock?.release().catch(()=>{});wakeLock=null;
    if(document.fullscreenElement)document.exitFullscreen().catch(()=>{});
    view.width=160;view.height=100;image=null;
    dialog.close();
    if(reason)toast(reason);
    if(s.id){
      $('gameLaunch').disabled=true;
      const closing=post({op:'stop',id:s.id},undefined,true).catch(()=>{});
      await Promise.race([closing,new Promise(resolve=>setTimeout(resolve,700))]);
    }
    if(!owner){scheduleState(0);nextFrame(0)}
  }
  $('gameLaunch').onclick=async()=>{
    if(owner||!online||!state?.game?.title)return;
    if(showActive())return toast(tr('Najpierw zakończ pokaz Studio.','End the Studio clip first.'));
    if(!state.power||!state.brightness)return toast(tr('Włącz ekran i zwiększ jasność.','Turn on the display and raise the brightness.'));
    if(state.stats?.panel_fault)return toast(tr('Sprawdź sterownik matrycy.','Check the display driver first.'));
    const s=owner={id:null,seq:0,cursor:0,held:0,pressed:0,paused:false,fast:-1000,next:0,
      fps:35,rate:16000,rtt:0,timer:null,abort:new AbortController(),errors:0,fetching:false};
    clearTimeout(pollTimer);++sequence;cancelFrames();
    put('gameTitle',state.game.title);
    clearInput(s);describe(s);
    dialog.showModal();
    enableAudio();keepAwake(s);
    // Let a late start complete so an immediate Back can still stop it.
    const start=new AbortController(),timeout=setTimeout(()=>start.abort(),5000);
    try{
      const response=await post({op:'start'},start.signal);
      const data=await response.json();
      if(!response.ok){
        const reason=data.error==='busy'?tr('Gra jest już otwarta na innym urządzeniu.','Another controller is connected.'):
          tr('Uruchom grę ponownie za chwilę.','Try starting the game again in a moment.');
        return leave(s,reason);
      }
      s.id=data.id;s.rate=data.rate;
      if(owner!==s){post({op:'stop',id:s.id},undefined,true).catch(()=>{});return}
      pump(s);
    }catch{leave(s,tr('Brak połączenia z grą.','Could not connect to the game.'))}
    finally{clearTimeout(timeout)}
  };
  window.addEventListener('blur',()=>{
    if(owner){clearInput(owner);expedite(owner,true)}
  });
  document.addEventListener('visibilitychange',()=>{
    if(!owner)return;
    if(document.hidden){clearInput(owner);pause(owner,true);flushAudio()}
    else {keepAwake(owner);pump(owner)}
  });
  window.addEventListener('pagehide',()=>leave(owner));
})();
