'use strict';

// The game and the browser's audio output have separate clocks. Adjust
// the queue only inside completely silent stereo blocks. A sound in either
// channel keeps its original sample count, sample rate and pitch.
function gameAudioFrames(samples,rate,lead){
  const frames=samples.length/2;
  if((lead>=.032&&lead<=.096)||samples.some(value=>value!==0))return frames;
  return Math.max(0,frames+Math.round((.064-lead)*rate));
}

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
  let stickBox=null,stickTurn=0,aimDrag=null;
  let quality=get('gamePicture',1),audible=get('gameAudio',true);
  let contrast=get('gameContrast',38);
  let framing=get('gameFraming',1);
  if(![0,1,2].includes(framing))framing=1;
  if(!Number.isInteger(contrast)||contrast<0||contrast>100)contrast=38;
  if(![0,1,2].includes(quality))quality=1;
  let image=null,anim=0,latest=null;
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
    const now=ac.currentTime;
    if(speaker.until>now+.28)flushAudio();
    if(speaker.until<now+.002)speaker.until=now+.064;
    const length=gameAudioFrames(samples,rate,speaker.until-now);
    if(!length)return;
    const buffer=ac.createBuffer(2,length,rate);
    if(length*2===samples.length){
      const l=buffer.getChannelData(0),r=buffer.getChannelData(1);
      for(let i=0;i<length;i++){
        l[i]=samples[2*i]/32768;r[i]=samples[2*i+1]/32768;
      }
    }
    const source=ac.createBufferSource();
    source.buffer=buffer;source.connect(ac.destination);
    source.onended=()=>queue.delete(source);
    source.start(speaker.until);queue.add(source);
    speaker.until+=buffer.duration;
  }
  function clearImages(){
    cancelAnimationFrame(anim);
    latest=null;anim=0;
  }
  function paintGame(){
    anim=0;
    if(!owner||owner.paused||!latest)return;
    const f=latest;latest=null;
    if(view.width!==f.w||view.height!==f.h||!image){
      view.width=f.w;view.height=f.h;
      image=ctx.createImageData(f.w,f.h);
    }
    const rgba=new Uint32Array(image.data.buffer);
    for(let i=0;i<rgba.length;i++)rgba[i]=f.palette[f.pixels[i]];
    ctx.putImageData(image,0,0);
  }
  function showMessage(s){
    $('gameMessage').hidden=!s;
    put('gameMessage',s);
  }
  function showRate(s){
    if(owner!==s)return;
    const ready=s.cursor>0;
    $('gameStatus').classList.toggle('ready',ready&&!s.paused&&!s.errors);
    put('gameStatus',s.errors?tr('Ponowne łączenie…','Reconnecting…'):!ready?tr('Uruchamianie…','Starting…'):
        s.paused?tr('Pauza','Paused'):s.fps+' FPS'+(s.rtt?' · '+s.rtt+' ms':''));
  }
  function describe(s){
    if(owner!==s)return;
    const ready=s.cursor>0;
    showRate(s);
    showMessage(!ready?tr('Wczytywanie gry…','Loading game…'):s.paused?
        tr('Pauza · naciśnij ▶','Paused · press ▶'):!quality?
        tr('Obraz na matrycy 64 × 64','Playing on the 64 × 64 display'):'');
    put('gameQuality',[tr('Tylko LED','LED only'),tr('Płynny','Smooth'),tr('Szczegóły','Detail')][quality]);
    label($('gameQuality'),tr('Zmień jakość podglądu','Change preview quality'));
    const format=['LED '+tr('Pełny','Full'),'LED 4:3','LED Zoom'][framing];
    put('gameFraming',format);
    label($('gameFraming'),format+' · '+tr('Zmień kadr matrycy','Change LED framing'));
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
    if(word(0)!==0x5043||!((w===160&&h===100)||(w===320&&h===200)||(w===96&&h===60))||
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
      latest={w,h,palette,pixels:new Uint8Array(buffer,offset,w*h)};
      offset+=w*h;
    }
    if(latest&&!anim)anim=requestAnimationFrame(paintGame);
  }
  function post(body,signal,keepalive=false){
    return fetch('api/game?deflate=1',{method:'POST',credentials:'same-origin',cache:'no-store',
      headers:{'Content-Type':'application/json'},body:JSON.stringify(body),signal,keepalive});
  }
  function payload(s,op){
    const seq=++s.seq;
    const body={op,id:s.id,seq,held:s.held,pressed:s.pressed,paused:s.paused,contrast,framing,
      turn:stickTurn,aim:Math.round(s.aim)&65535,after:s.cursor};
    // Keep short taps until a successful POST. A newer release may reach
    // the Pi first on a mobile connection. The server deduplicates by seq.
    if(s.edges.length)body.edges=s.edges.slice();
    if(s.pressed){
      s.edges.push([seq,s.pressed]);
      if(s.edges.length>6)s.edges.shift();
    }
    s.sent[seq&63]={seq:seq&65535,at:now()};
    s.pressed=0;
    return body;
  }
  function accepted(s,seq){
    while(s.edges.length&&s.edges[0][0]<=seq)s.edges.shift();
  }
  function frameAck(s,seq){
    // The engine echoes the input seen by this tick. Count the return of
    // the actual frame, including a queued stream, once per sequence.
    const entry=s.sent[seq&63];
    if(!entry||entry.seq!==seq)return;
    s.sent[seq&63]=null;
    s.rtt=Math.round(now()-entry.at);
    showRate(s);
  }
  function setHUD(health=-1,armor=-1,ammo=-1){
    const show=health>=0&&armor>=0;
    $('gameHUD').setAttribute('aria-hidden',String(!show));
    if(!show)return;
    put('gameHealth',health);put('gameArmor',armor);put('gameAmmo',ammo<0?'–':ammo);
    $('gameHealth').parentElement.classList.toggle('low',health<=25);
    $('gameAmmo').parentElement.classList.toggle('low',ammo===0);
  }
  function paintSlider(){
    const node=$('gameTone');
    node.value=contrast;
    node.style.setProperty('--position',contrast+'%');
    put('gameToneValue',contrast);
  }
  // Send an edge independently of the picture stream. A small token bucket
  // coalesces rapid stick or slider moves within the 24 requests/s relay cap.
  // Normal presses never have to wait for a video response or a heartbeat.
  function expedite(s,force=false,edge=false){
    if(!s.id||owner!==s)return;
    clearTimeout(s.heartbeat);
    const t=now();
    s.urgent||=edge;
    const period=s.polling?120:50;
    s.credits=Math.min(6,s.credits+(t-s.budgetAt)/period);
    s.budgetAt=t;
    // Reserve capacity for a press, reversal or release while dragging.
    const wait=Math.max((s.urgent?3:40)-(t-s.fast),((s.urgent?1:3)-s.credits)*period,
      s.inflight.size>=(s.urgent?5:3)?10:0);
    if(!force&&wait>0){
      s.heartbeat=setTimeout(()=>expedite(s),Math.ceil(wait));
      return;
    }
    s.credits=Math.max(0,s.credits-1);s.fast=t;s.urgent=false;
    const body=payload(s,'input'),controller=new AbortController();
    const timeout=setTimeout(()=>controller.abort(),1450);
    s.inflight.add(controller);
    post(body,controller.signal).then(r=>{
      if(owner!==s)return;
      if(r.status===409)return leave(s,tr('Gra zakończona','Game ended'));
      if(!r.ok)throw Error('Controller disconnected');
      accepted(s,body.seq);
      if(!s.polling&&s.errors){s.errors=0;describe(s)}
    }).catch(()=>{
      if(owner!==s||s.seq!==body.seq)return;
      if(!s.polling&&++s.errors>=5)leave(s,tr('Utracono połączenie z grą.','Lost game connection.'));
    }).finally(()=>{clearTimeout(timeout);s.inflight.delete(controller)});
    if(!s.polling&&!document.hidden)
      s.heartbeat=setTimeout(()=>expedite(s),s.paused?220:115);
  }
  function cancelFeed(s){
    clearTimeout(s.stale);
    s.feed?.abort();s.feed=null;
  }
  async function beginFeed(s){
    cancelFeed(s);
    if(owner!==s||!s.id||s.paused||s.polling||document.hidden)return;
    const mode=quality,sound=audible,feed=s.feed=new AbortController();
    const watchdog=ms=>{
      clearTimeout(s.stale);
      s.stale=setTimeout(()=>feed.abort(),ms);
    };
    watchdog(1800);
    try{
      const response=await post({op:'stream',id:s.id,after:s.cursor,quality:mode,sound,adaptive:true},feed.signal);
      if(s.feed!==feed||owner!==s)return;
      if(response.status===409)return leave(s,tr('Gra zakończona','Game ended'));
      if(!response.ok||!response.body?.getReader)throw Error('Streaming unavailable');
      const reader=response.body.getReader();
      const packet=new Uint8Array(144*1024),head=new DataView(packet.buffer);
      let used=0,need=16;
      while(owner===s&&s.feed===feed){
        const {done,value}=await reader.read();
        if(s.feed!==feed||owner!==s)return;
        if(done)throw Error('Stream ended');
        let offset=0;
        while(offset<value.length){
          const n=Math.min(need-used,value.length-offset);
          packet.set(value.subarray(offset,offset+n),used);
          offset+=n;used+=n;
          if(used<need)continue;
          if(need===16){
            need=16+head.getUint32(0,true);
            if(need<32||need>packet.length||head.getUint16(14,true)!==1)throw Error('Invalid game envelope');
            continue;
          }
          const fps=head.getUint16(4,true);
          if(fps>=20&&fps<=72)s.fps=fps;
          setHUD(head.getInt16(8,true),head.getInt16(10,true),head.getInt16(12,true));
          unpack(s,packet.buffer.slice(16,need),mode);
          frameAck(s,head.getUint16(6,true));
          if(!s.ready){s.ready=true;describe(s)}
          watchdog(1100);
          used=0;need=16;
        }
      }
    }catch{
      if(owner!==s||s.feed!==feed)return;
      // Some HTTP intermediaries buffer long responses. Preserve play and
      // independent key edges on these connections with bounded short polls.
      cancelFeed(s);clearTimeout(s.heartbeat);
      s.polling=true;clearImages();flushAudio();
      pump(s);
    }
  }
  async function pump(s){
    if(owner!==s||document.hidden||s.fetching||!s.polling)return;
    clearTimeout(s.timer);
    s.fetching=true;
    const start=now(),mode=quality;
    const period=s.paused?230:78;
    s.next=start+period;
    const timeout=setTimeout(()=>s.abort.abort(),2400);
    const body={...payload(s,'sync'),quality:mode,sound:audible&&!s.paused};
    try{
      const response=await post(body,s.abort.signal);
      if(owner!==s)return;
      if(response.status===409)return leave(s,s.cursor?tr('Gra zakończona','Game ended'):
          tr('Nie udało się uruchomić gry.','Could not start the game.'));
      if(!response.ok)throw Error('Controller disconnected');
      const buffer=await response.arrayBuffer();
      if(owner!==s)return;
      const fps=Number(response.headers.get('X-Game-Fps'));
      const status=response.headers.get('X-Game-Status');
      if(status)setHUD(...status.split(',').map(Number));
      if(fps>=20&&fps<=72)s.fps=fps;
      accepted(s,body.seq);
      frameAck(s,Number(response.headers.get('X-Game-Input')));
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
  function update(s,analog=false){
    let bits=latched?2:0;
    for(const mask of touches.values())bits|=mask;
    for(const mask of keyboard.values())bits|=mask;
    if(s.paused)bits=0;
    s.pressed|=bits&~s.held;
    const changed=bits!==s.held;
    s.held=bits;
    if(changed||analog)expedite(s,false,changed);
    if(changed){
      for(const button of buttons)button.dataset.down=String(!!(bits&(1<<Number(button.dataset.pad))));
      pressed($('gameRun'),!!(bits&2));
    }
  }
  function centerStick(){
    stickId=stickBox=null;stickTurn=0;thumb.style.transform='';stick.dataset.down='false';
  }
  function clearInput(s){
    touches.clear();keyboard.clear();latched=false;centerStick();aimDrag=null;
    s.held=s.pressed=0;s.edges.length=0;s.urgent=false;
    for(const button of buttons)button.dataset.down='false';
    pressed($('gameRun'),false);
  }
  function steer(e){
    if(!owner||owner.paused||stickId!==e.pointerId)return;
    const r=stickBox;
    let x=(e.clientX-r.left)/r.width*2-1,y=(e.clientY-r.top)/r.height*2-1;
    const length=Math.hypot(x,y);
    let bits=0;
    // A small centre zone allows fine adjustments. A little hysteresis
    // avoids a stream of press/release pairs along a diagonal.
    const last=touches.get(e.pointerId)||0;
    if(Math.abs(x)>Math.max(.11,Math.abs(y)*((last&192) ? .13 : .19)))bits|=1<<(x<0?6:7);
    if(Math.abs(y)>Math.max(.14,Math.abs(x)*((last&48) ? .25 : .34)))bits|=1<<(y<0?4:5);
    const turn=bits&192?Math.sign(x)*Math.min(100,Math.max(10,Math.round((Math.abs(x)-.06)*12)*10)):0;
    const analog=turn!==stickTurn;
    stickTurn=turn;
    const scale=53/Math.max(1,length);
    thumb.style.transform='translate('+x*scale+'%,'+y*scale+'%)';
    touches.set(e.pointerId,bits);update(owner,analog);
  }
  stick.onpointermove=steer;
  for(const node of [...buttons,stick]){
    node.onpointerdown=e=>{
      if(!owner||owner.paused||e.button!==0||(node===stick&&stickId!==null))return;
      e.preventDefault();node.setPointerCapture(e.pointerId);
      if(node===stick){stickId=e.pointerId;stickBox=stick.getBoundingClientRect();stick.dataset.down='true';steer(e)}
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
      expedite(owner,false,true);
    };
  }
  // Drag across the picture to aim independently of walking or firing.
  // Cumulative travel lets a newer packet replace stale intermediate moves.
  view.onpointerdown=e=>{
    if(!owner||owner.paused||aimDrag||e.button!==0||!quality)return;
    e.preventDefault();view.setPointerCapture(e.pointerId);
    aimDrag={id:e.pointerId,x:e.clientX,scale:1024/Math.max(1,view.getBoundingClientRect().width),first:true};
  };
  view.onpointermove=e=>{
    if(!owner||owner.paused||aimDrag?.id!==e.pointerId)return;
    const dx=e.clientX-aimDrag.x;
    if(!dx)return;
    owner.aim=(owner.aim+dx*aimDrag.scale)%65536;
    aimDrag.x=e.clientX;
    expedite(owner,false,aimDrag.first);aimDrag.first=false;
  };
  view.onpointerup=view.onpointercancel=view.onlostpointercapture=e=>{
    if(aimDrag?.id!==e.pointerId)return;
    if(e.type==='pointerup')view.onpointermove(e);
    aimDrag=null;
    if(owner&&!owner.paused)expedite(owner,false,true);
  };
  dialog.oncontextmenu=e=>e.preventDefault();
  dialog.oncancel=e=>{e.preventDefault();pause(owner,true)};
  const onKey=e=>{
    const s=owner;
    if(!s||e.metaKey||e.altKey)return;
    if(e.type==='keydown'&&e.target===$('gameTone')&&
       /^(Arrow|Home|End|Page)/.test(e.code))return;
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
    cancelFeed(s);describe(s);expedite(s,true);
    if(s.polling)pump(s);
    else if(!on)beginFeed(s);
  }
  $('gameRun').onclick=()=>{if(owner&&!owner.paused){latched=!latched;update(owner)}};
  $('gamePause').onclick=()=>{if(owner)pause(owner,!owner.paused)};
  $('gameTone').oninput=e=>{
    contrast=e.target.valueAsNumber;paintSlider();
    if(owner)expedite(owner);
  };
  $('gameTone').onchange=()=>save('gameContrast',contrast);
  $('gameTone').onpointerup=e=>e.target.blur();
  $('gameFraming').onclick=()=>{
    if(!owner)return;
    framing=(framing+1)%3;save('gameFraming',framing);describe(owner);expedite(owner);
  };
  $('gameQuality').onclick=()=>{
    if(!owner)return;
    quality=(quality+1)%3;save('gamePicture',quality);clearImages();
    beginFeed(owner);
    describe(owner);
  };
  $('gameSound').onclick=()=>{
    audible=!audible;save('gameAudio',audible);enableAudio();
    if(owner)beginFeed(owner);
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
    clearTimeout(s.heartbeat);cancelFeed(s);
    for(const request of s.inflight)request.abort();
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
      feed:null,stale:null,heartbeat:null,inflight:new Set(),credits:6,budgetAt:now(),ready:false,polling:false,
      aim:0,edges:[],sent:[],urgent:false,
      fps:35,rate:16000,rtt:0,timer:null,abort:new AbortController(),errors:0,fetching:false};
    clearTimeout(pollTimer);++sequence;cancelFrames();
    put('gameTitle',state.game.title);paintSlider();setHUD();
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
      expedite(s,true);beginFeed(s);
    }catch{leave(s,tr('Brak połączenia z grą.','Could not connect to the game.'))}
    finally{clearTimeout(timeout)}
  };
  window.addEventListener('blur',()=>{
    if(owner){clearInput(owner);expedite(owner,true)}
  });
  document.addEventListener('visibilitychange',()=>{
    if(!owner)return;
    if(document.hidden){clearInput(owner);pause(owner,true);flushAudio()}
    else {
      keepAwake(owner);expedite(owner,true);
      if(owner.polling)pump(owner);else beginFeed(owner);
    }
  });
  window.addEventListener('pagehide',()=>leave(owner));
})();
