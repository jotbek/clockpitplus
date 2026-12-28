'use strict';
(()=>{
  const dialog=$('atlasPanel'),tiles=$('atlasWorld'),ink=$('atlasInk'),address=$('atlasAddress');
  const choices=$('atlasChoices'),pin=$('atlasPin'),place=$('atlasPlace'),status=$('atlasStatus');
  const world=$('atlasSquare'),labelLayer=ink.getContext('2d');
  const preview=$('atlasPixels').getContext('2d');
  const swatch=canvas(192).getContext('2d',{willReadFrequently:true});
  const reduced=()=>matchMedia('(prefers-reduced-motion: reduce)').matches;
  const wait=ms=>new Promise(resolve=>setTimeout(resolve,ms));
  const camera=m=>({center:m.getCenter().toArray(),zoom:m.getZoom(),pitch:m.getPitch(),bearing:m.getBearing()});
  const destinations=[
    {en:'Warsaw',pl:'Warszawa',center:[21.0053,52.2327],zoom:15.35,bearing:-27},
    {en:'New York',pl:'Nowy Jork',center:[-73.985,40.7496],zoom:15.25,bearing:26},
    {en:'Tokyo',pl:'Tokio',center:[139.7004,35.6896],zoom:15.7,bearing:-32},
    {en:'Alps',pl:'Alpy',center:[6.865,45.832],zoom:10.4,bearing:38,relief:true}
  ];
  let active=null,lastView=null,styles=null,nextQuery=0;
  const tripName=d=>d[language]||d.en;
  const mapZoom=z=>z+Math.log2(Math.max(290,world.clientWidth)/375);
  function message(text=''){
    $('atlasMessage').hidden=!text;
    put('atlasMessage',text);
  }
  function loading(text){
    $('atlasLoad').hidden=!text;
    if(text)$('atlasLoad').querySelector('span').textContent=text;
  }
  function controls(s){
    const ready=!!s.map&&s.ready;
    for(const id of ['atlasNorth','atlasPlus','atlasMinus','atlasTilt','atlasRelief',
          'atlasOrbit','atlasLabels','atlasSubmit','atlasAddress'])
      $(id).disabled=!ready||s.saving;
    for(const b of $('atlasTrips').children)b.disabled=!ready||s.saving;
    pin.disabled=!s.shown||s.saving;
    pressed($('atlasTilt'),ready&&s.map.getPitch()>7);
    pressed($('atlasRelief'),s.relief);
    pressed($('atlasOrbit'),s.orbit);
    pressed($('atlasLabels'),s.labels);
  }
  function engineCSS(){
    if(!styles)styles=new Promise((resolve,reject)=>{
      const link=document.createElement('link');
      link.rel='stylesheet';link.href='maplibre/maplibre-gl.css?deflate=1';
      link.onload=resolve;
      link.onerror=()=>{styles=null;link.remove();reject(new Error('CSS'))};
      document.head.append(link);
    });
    return styles;
  }

  // The reticle follows a selected place, not the center of the phone.
  // Avoid drawing a pin or labels on the far side of the globe.
  function project(map,coord){
    const center=map.getCenter(),dx=((coord[0]-center.lng+540)%360+360)%360-180;
    if(map.getZoom()<6){
      const rad=Math.PI/180,n=center.lat*rad,p=coord[1]*rad;
      if(Math.sin(n)*Math.sin(p)+Math.cos(n)*Math.cos(p)*Math.cos(dx*rad)<.06)return null;
    }
    const p=map.project([center.lng+dx,coord[1]]);
    return Number.isFinite(p.x)&&Number.isFinite(p.y)?p:null;
  }
  function findNames(s){
    const m=s.map,z=m.getZoom(),high=z>=13;
    s.names=[];
    if(!s.labels||!s.ready)return;
    const add=(layer,max)=>{
      const seen=new Set();
      const items=m.querySourceFeatures('streets',{sourceLayer:layer});
      if(layer==='place')items.sort((a,b)=>(a.properties.rank||99)-(b.properties.rank||99));
      for(const item of items){
        if(seen.size>=max)break;
        const prop=item.properties;
        let name=prop['name:'+language]||prop.name||prop.name_en;
        if(!name||name.length>42||seen.has(name))continue;
        if(layer==='place'){
          if(z<4&&prop.class!=='country')continue;
          if(z>=6&&prop.class==='country')continue;
          if(z>=11&&['continent','state'].includes(prop.class))continue;
        }
        let coords=item.geometry.coordinates;
        if(item.geometry.type==='MultiLineString')coords=coords[0];
        let mid=coords;
        if(item.geometry.type==='LineString'||item.geometry.type==='MultiLineString'){
          if(coords.length<2)continue;
          const i=Math.floor(coords.length/2);
          mid=[(coords[i][0]+coords[i-1][0])/2,(coords[i][1]+coords[i-1][1])/2];
        }else if(item.geometry.type!=='Point')continue;
        const p=project(m,mid);
        if(!p||p.x< -40||p.y< -40||p.x>world.clientWidth+40||p.y>world.clientHeight+40)continue;
        s.names.push({name,center:mid,road:layer!=='place'});seen.add(name);
      }
    };
    add('place',high?4:40);
    if(high)add('transportation_name',65);
  }
  function lettering(s){
    const m=s.map,w=world.clientWidth,h=world.clientHeight,d=Math.min(devicePixelRatio||1,2);
    if(ink.width!==Math.round(w*d)||ink.height!==Math.round(h*d)){
      ink.width=Math.round(w*d);ink.height=Math.round(h*d);
    }
    const c=labelLayer;
    c.setTransform(d,0,0,d,0,0);c.clearRect(0,0,w,h);
    if(!s.labels)return;
    const boxes=[[w-58,0,w,60],[w-60,h-115,w,h],[0,h-50,108,h]];
    if(s.point)boxes.push([s.point.x-12,s.point.y-12,s.point.x+12,s.point.y+12]);
    c.lineJoin='round';c.textAlign='center';c.textBaseline='middle';
    c.strokeStyle='#071829f0';c.lineWidth=3.6;
    for(const item of s.names){
      const p=project(m,item.center);
      if(!p||p.y<14||p.y>h-14)continue;
      c.font=item.road?'550 12px system-ui':'bold 14px system-ui';
      const margin=c.measureText(item.name).width/2+6;
      const x=Math.round(p.x),y=Math.round(p.y);
      if(x<margin||x>w-margin||boxes.some(([l,t,r,b])=>x+margin>l&&x-margin<r&&y+13>t&&y-13<b))continue;
      c.fillStyle=item.road?'#fdf8e3':'#fff';
      c.strokeText(item.name,x,y);c.fillText(item.name,x,y);
      boxes.push([x-margin,y-13,x+margin,y+13]);
    }
  }
  function overlay(s){
    const m=s.map,center=m.getCenter().wrap(),w=world.clientWidth;
    const target=$('atlasTarget');
    const p=s.mark&&project(m,s.mark);
    s.point=p&&p.x>=0&&p.x<w&&p.y>=0&&p.y<world.clientHeight?p:null;
    target.hidden=!s.point;
    if(s.point){target.style.left=p.x+'px';target.style.top=p.y+'px'}
    $('atlasNorth').querySelector('i').style.transform='rotate('+(-m.getBearing())+'deg)';
    put('atlasCoords',center.lat.toFixed(5)+'°, '+center.lng.toFixed(5)+'°');
    const meters=40075016.69*Math.cos(center.lat*Math.PI/180)/(512*2**m.getZoom());
    const base=10**Math.floor(Math.log10(95*meters));
    const distance=[5,2,1].find(n=>n*base/meters<=95)*base;
    $('atlasScale').style.width=Math.max(43,distance/meters)+'px';
    put('atlasScale',distance>=1000?distance/1000+' km':Math.round(distance)+' m');
    lettering(s);
  }

  // Take one snapshot during a WebGL render while the default buffer is
  // still valid. Three by three samples give thin bright roads some weight.
  function sample(s){
    const map=s.map,src=map.getCanvas();
    swatch.imageSmoothingEnabled=true;swatch.imageSmoothingQuality='medium';
    swatch.fillStyle='#06132d';swatch.fillRect(0,0,192,192);
    swatch.drawImage(src,0,0,192,192);
    const data=swatch.getImageData(0,0,192,192).data;
    const packet=new Uint8Array(36+12288);
    packet.set(s.key);
    const n=++s.serial;
    new DataView(packet.buffer).setUint32(32,n);
    const screen=preview.createImageData(64,64),out=screen.data;
    const cx=s.point?Math.round(s.point.x*64/world.clientWidth-.5):-10;
    const cy=s.point?Math.round(s.point.y*64/world.clientHeight-.5):-10;
    let j=36,i=0;
    for(let y=0;y<64;y++)for(let x=0;x<64;x++){
      let r=0,g=0,b=0,peak=-1,best=0;
      for(let v=0;v<3;v++)for(let u=0;u<3;u++){
        const a=((3*y+v)*192+3*x+u)*4;
        r+=data[a];g+=data[a+1];b+=data[a+2];
        const value=data[a]*.34+data[a+1]*.54+data[a+2]*.12;
        if(value>peak){peak=value;best=a}
      }
      const weight=Math.max(0,Math.min(.43,(peak-(r*.34+g*.54+b*.12)/9)/250));
      const channel=(sum,c)=>Math.min(255,Math.max(0,Math.round((sum*(1-weight)/9+c*weight-19)*1.13)));
      let red=channel(r,data[best]),green=channel(g,data[best+1]),blue=channel(b,data[best+2]);
      const radius=(x-cx)**2+(y-cy)**2;
      if(radius<=5){
        red=255;green=radius===0?255:radius>=4?103:35;blue=radius===0?200:17;
      }
      packet[j++]=out[i++]=red;packet[j++]=out[i++]=green;packet[j++]=out[i++]=blue;
      out[i++]=255;
    }
    preview.putImageData(screen,0,0);
    s.pending={packet,n};
    flush(s);
  }

  // At most one upload in flight. A newer camera position replaces the
  // waiting frame. A quiet map sends a heartbeat instead of redundant RGB.
  function flush(s){
    if(active!==s||s.busy||!s.pending)return;
    const {packet,n}=s.pending;
    s.pending=null;s.busy=true;
    const t=performance.now();
    request('atlas/frame',packet,false,s.abort.signal).then(result=>{
      if(active!==s)return;
      if(result.seq!==n)throw Error('stale');
      s.ack=n;s.lastAck=performance.now();
      if(!s.shown){
        s.shown=true;loading('');controls(s);
        status.classList.add('live');
        put('atlasStatus',tr('Na matrycy','Live on LED'));
      }
      put('atlasRate','64 × 64  ·  '+Math.round(s.lastAck-t)+' ms');
    }).catch(()=>lost(s)).finally(()=>{
      s.busy=false;flush(s);
    });
  }
  async function heartbeat(s){
    if(active!==s||!s.id||s.keep||performance.now()-s.lastAck<2000)return;
    s.keep=true;
    try{await request('atlas',{op:'keep',id:s.id},false,s.abort.signal)}
    catch{lost(s)}
    finally{s.keep=false}
  }
  function frame(s){
    if(active!==s||!s.ready||s.frozen||document.hidden)return;
    const now=performance.now(),dt=now-s.lastFrame;
    if(dt<70){
      if(!s.due)s.due=setTimeout(()=>{
        s.due=0;
        if(active===s&&!s.frozen)s.map.triggerRepaint();
      },72-dt);
      return;
    }
    clearTimeout(s.due);s.due=0;s.lastFrame=now;
    overlay(s);
    if(!s.shown&&(!s.hasBase||!s.map.isSourceLoaded('streets')))return;
    if(s.relief&&!s.map.isSourceLoaded('relief')&&!s.shown)return;
    try{
      sample(s);
      if(s.saving){s.frozen=true;s.saveSequence=s.serial}
    }catch{
      failed(s,tr('Przeglądarka nie może odczytać obrazu mapy.','The browser could not read map pixels.'));
    }
  }
  function lost(s){
    if(active===s)leave(s,tr('Sterowanie mapą zakończone. Otwórz ją ponownie.','Map control ended. Reopen the map to reconnect.'));
  }
  function failed(s,text){
    if(active!==s||s.failed)return;
    clearInterval(s.ping);clearTimeout(s.timeout);
    s.ready=false;s.failed=true;controls(s);
    put('atlasStatus',tr('Brak mapy','Unavailable'));
    status.classList.remove('live');
    loading(text);
    release(s);
  }
  function release(s){
    if(!s.id)return;
    const id=s.id;s.id=null;
    fetch('api/atlas',{method:'POST',credentials:'same-origin',keepalive:true,
      headers:{'Content-Type':'application/json'},body:JSON.stringify({op:'close',id})}).catch(()=>{});
  }
  function leave(s,notice=''){
    if(!s||active!==s)return;
    active=null;
    clearTimeout(s.due);clearTimeout(s.timeout);clearInterval(s.ping);
    clearTimeout(s.retry);clearTimeout(s.labelTimer);
    s.search?.abort();s.abort.abort();s.resize?.disconnect();
    if(s.map){
      if(s.shown)lastView={...camera(s.map),mark:s.mark,title:s.title,relief:s.relief};
      s.map.remove();
    }
    release(s);
    address.value='';choices.replaceChildren();choices.hidden=true;message();
    tiles.replaceChildren();labelLayer.clearRect(0,0,ink.width,ink.height);
    preview.clearRect(0,0,64,64);
    $('atlasTarget').hidden=true;
    if($('modal').open)closeModal();
    dialog.close();
    if(notice)toast(notice);
    scheduleState(110);nextFrame(0);
  }
  pin.onclick=async()=>{
    const s=active;
    if(!s?.shown||s.saving)return;
    stop(s);s.saving=true;controls(s);message();
    // Require a freshly rendered and acknowledged frame at the final pose.
    // The browser cannot pin a stale response from the middle of a flight.
    const end=performance.now()+4600;
    try{
      while(active===s&&!s.map.areTilesLoaded()&&performance.now()<end-1900)await wait(40);
      if(active!==s)return;
      s.map.triggerRepaint();
      while(active===s&&(!s.frozen||s.ack<s.saveSequence)&&performance.now()<end)await wait(25);
      if(active!==s)return;
      if(!s.frozen||s.ack!==s.saveSequence)throw Error('timeout');
      await request('atlas',{op:'pin',id:s.id});
      s.id=null;
      leave(s,tr('Widok zostaje na matrycy','View pinned on LED'));
    }catch{
      if(active!==s)return;
      s.saving=s.frozen=false;controls(s);s.map.triggerRepaint();
      message(tr('Nie udało się przypiąć widoku. Spróbuj ponownie.','Could not pin this view. Try again.'));
    }
  };

  function stop(s){
    if(!s?.map)return;
    s.orbit=false;
    if(s.spin)s.map.off('moveend',s.spin);
    s.map.stop();
    controls(s);
  }
  function spin(s){
    if(!s.orbit||active!==s||document.hidden)return;
    s.map.once('moveend',s.spin);
    s.map.rotateTo(s.map.getBearing()+105,{duration:12000,easing:t=>t,essential:true});
  }
  function relief(s,on){
    if(s.relief===on)return;
    s.style.terrain(s.map,on);s.relief=on;
    controls(s);
  }
  function fly(s,d){
    if(!s.ready||s.saving)return;
    stop(s);choices.hidden=true;message();
    address.blur();
    s.title=tripName(d);s.mark=destinations.includes(d)?null:d.center;
    place.querySelector('b').textContent=s.title;
    place.disabled=s.matches.length<2;
    for(const b of $('atlasTrips').children)b.setAttribute('aria-current',String(b.textContent===s.title));
    if('relief' in d)relief(s,!!d.relief);
    else if(destinations.includes(d)||d.zoom>14)relief(s,false);
    const m=s.map,dist=m.getCenter().distanceTo({lng:d.center[0],lat:d.center[1]});
    const pitch=d.zoom<=11&&!d.relief?15:d.relief?62:51;
    m.flyTo({center:d.center,zoom:Math.min(19.8,mapZoom(d.zoom)),pitch,bearing:d.bearing??-25,
      curve:1.55,duration:reduced()?0:Math.min(5600,1750+Math.sqrt(dist)*1.32)});
  }
  function locations(s,results){
    s.matches=results;
    choices.replaceChildren();
    for(const d of results){
      const b=button(tripName(d),()=>fly(s,d),'');
      choices.append(b);
    }
    fly(s,results[0]);
  }
  function result(feature){
    const c=feature.geometry?.coordinates,p=feature.properties||{};
    if(feature.geometry?.type!=='Point'||!c||c.length!==2||!c.every(Number.isFinite)||
        Math.abs(c[0])>180||Math.abs(c[1])>85)return null;
    const street=[p.street,p.housenumber].filter(Boolean).join(' ');
    const name=[...new Set([p.name!==p.street&&p.name,street,p.city||p.county||p.state,p.country].filter(Boolean))].join(', ');
    if(!name)return null;
    const zoom={country:5,state:7,county:9,city:12,district:14,locality:15,street:16.5,house:17.65}[p.type]||16.35;
    return {en:name.slice(0,160),center:c,zoom};
  }
  function coordinates(text){
    const match=/^([+-]?\d{1,2}(?:\.\d+)?)\s*[,; ]\s*([+-]?\d{1,3}(?:\.\d+)?)$/.exec(text);
    if(!match)return null;
    const lat=+match[1],lng=+match[2];
    if(Math.abs(lng)>180||Math.abs(lat)>85)return false;
    return {en:text,center:[lng,lat],zoom:16.25};
  }
  $('atlasForm').onsubmit=async e=>{
    e.preventDefault();
    const s=active,q=address.value.trim();
    if(!s?.ready||s.saving||!q)return;
    s.search?.abort();choices.hidden=true;message();address.blur();
    const point=coordinates(q);
    if(point===false)return message(tr('Sprawdź szerokość i długość geograficzną.','Check the latitude and longitude.'));
    if(point)return locations(s,[point]);
    if(q.length<3)return message(tr('Wpisz przynajmniej trzy znaki.','Enter at least three characters.'));
    const key=q.toLowerCase();
    if(s.cache.has(key))return locations(s,s.cache.get(key));
    if(performance.now()<nextQuery)return message(tr('Odczekaj chwilę przed kolejnym wyszukiwaniem.','Wait a moment before searching again.'));
    nextQuery=performance.now()+1500;
    message(tr('Szukam miejsca…','Finding a place…'));
    const abort=s.search=new AbortController();
    const deadline=setTimeout(()=>abort.abort(),9000);
    try{
      // Explicit submissions only. The Pi never sees search terms.
      const params=new URLSearchParams({q,limit:6});
      const response=await fetch('https://photon.komoot.io/api/?'+params,
        {signal:abort.signal,credentials:'omit',referrerPolicy:'no-referrer',cache:'no-store'});
      if(!response.ok)throw Error('search');
      const payload=await response.json();
      if(active!==s||s.search!==abort)return;
      const list=payload.features.map(result).filter(Boolean);
      const places=list.filter((d,i)=>list.findIndex(a=>a.en===d.en)===i);
      if(!places.length)return message(tr('Brak wyników. Dopisz nazwę miasta.','No match. Include a city name.'));
      if(s.cache.size>=16)s.cache.delete(s.cache.keys().next().value);
      s.cache.set(key,places);locations(s,places);
    }catch{
      if(active===s&&s.search===abort)
        message(tr('Wyszukiwarka nie odpowiada. Użyj współrzędnych lub wybierz miasto.','Search is unavailable. Try coordinates or a city below.'));
    }finally{clearTimeout(deadline)}
  };
  function cancelSearch(s){
    s.search?.abort();s.search=null;message();choices.hidden=true;
  }
  address.oninput=()=>{if(active)cancelSearch(active)};
  place.onclick=()=>{
    if(!active?.matches.length)return;
    message();
    for(const b of choices.children)b.setAttribute('aria-current',String(active.title===b.textContent));
    choices.hidden=!choices.hidden;
    if(!choices.hidden)$('atlasSearch').scrollIntoView({block:'nearest'});
  };
  function edit(fn){
    const s=active;
    if(!s?.ready||s.saving)return;
    stop(s);cancelSearch(s);fn(s,s.map);
  }
  $('atlasPlus').onclick=()=>edit((s,m)=>m.zoomIn());
  $('atlasMinus').onclick=()=>edit((s,m)=>m.zoomOut());
  $('atlasNorth').onclick=()=>edit((s,m)=>m.resetNorth());
  $('atlasTilt').onclick=()=>edit((s,m)=>{
    const up=m.getPitch()<8;
    if(!up)relief(s,false);
    m.easeTo({pitch:up?55:0,bearing:up?m.getBearing()||-25:0,duration:680});
  });
  $('atlasRelief').onclick=()=>edit((s,m)=>{
    relief(s,!s.relief);
    if(s.relief&&m.getPitch()<32)m.easeTo({pitch:55,duration:700});
  });
  $('atlasLabels').onclick=()=>{
    const s=active;if(!s?.ready)return;
    s.labels=!s.labels;findNames(s);overlay(s);controls(s);
  };
  $('atlasOrbit').onclick=()=>{
    const s=active;
    if(!s?.ready)return;
    if(s.orbit)return stop(s);
    edit(()=>{s.orbit=true;controls(s);spin(s)});
  };

  function connect(s,libre){
    const first=lastView||{...destinations[0],mark:null,
      zoom:mapZoom(destinations[0].zoom),title:tripName(destinations[0]),pitch:51};
    s.title=first.title;s.mark=first.mark;
    place.querySelector('b').textContent=s.title;
    place.disabled=true;
    const m=s.map=new libre.Map({
      container:tiles,style:s.style.atlasStyle(),center:first.center,zoom:first.zoom,
      pitch:first.pitch,bearing:first.bearing,minZoom:0,maxZoom:20,maxPitch:70,
      dragPan:true,scrollZoom:true,touchZoomRotate:true,touchPitch:true,dragRotate:true,
      doubleClickZoom:true,attributionControl:false,renderWorldCopies:false,
      pixelRatio:Math.min(1.65,devicePixelRatio||1),maxTileCacheSize:85,
      canvasContextAttributes:{antialias:true,preserveDrawingBuffer:false}
    });
    s.resize=new ResizeObserver(()=>{if(active===s)m.resize()});
    s.resize.observe(world);
    const refresh=()=>{
      if(active!==s||!s.ready)return;
      findNames(s);overlay(s);
    };
    m.on('error',e=>{
      if(active!==s)return;
      if(e.sourceId==='relief'&&s.relief){
        setTimeout(()=>{
          if(active!==s||!s.relief)return;
          relief(s,false);
          message(tr('Wysokości niedostępne. Pokazuję budynki i drogi.','Elevation unavailable. Showing buildings and roads.'));
        },0);
      }else if(!s.shown&&e.sourceId==='streets'){
        if(!e.tile)failed(s,tr('Brak połączenia z OpenFreeMap. Zamknij mapę, by wrócić do lotu offline.',
          'OpenFreeMap is unavailable. Close the map to return to the offline tour.'));
        else loading(tr('Czekam na dane z OpenFreeMap…','Waiting for OpenFreeMap…'));
      }
    });
    m.on('webglcontextlost',()=>{if(active===s)failed(s,tr('Utracono widok 3D. Otwórz mapę ponownie.','3D view lost. Reopen the map.'))});
    m.on('load',()=>{
      if(active!==s||s.failed)return;
      s.ready=true;
      if(m.getPitch()<=7)m.setLayoutProperty('towers','visibility','none');
      if(first.relief)relief(s,true);
      controls(s);refresh();m.triggerRepaint();
    });
    m.on('render',()=>frame(s));
    m.on('idle',refresh);
    m.on('moveend',refresh);
    m.on('pitchend',()=>{
      if(!s.ready||active!==s)return;
      const visible=m.getPitch()>7;
      if((m.getLayoutProperty('towers','visibility')!=='none')!==visible)
        m.setLayoutProperty('towers','visibility',visible?'visible':'none');
      controls(s);
    });
    m.on('sourcedata',e=>{
      if(e.sourceId==='streets'&&e.tile?.state==='loaded')s.hasBase=true;
      if(!s.ready||s.labelTimer)return;
      s.labelTimer=setTimeout(()=>{s.labelTimer=0;refresh()},540);
    });
    m.on('click',e=>{
      if(active!==s||!s.ready||s.saving)return;
      s.mark=e.lngLat.wrap().toArray();s.matches=[];
      s.title=tr('Wskazany punkt','Dropped pin');
      place.querySelector('b').textContent=s.title;place.disabled=true;
      m.triggerRepaint();
    });
    for(const action of ['pointerdown','wheel','keydown']){
      tiles.addEventListener(action,()=>{
        if(s.orbit)stop(s);
        cancelSearch(s);address.blur();
      },{signal:s.abort.signal,passive:true});
    }
    s.timeout=setTimeout(()=>{
      if(active===s&&!s.shown)
        failed(s,tr('Nie udało się pobrać mapy. Sprawdź dostęp do internetu i otwórz ponownie.','Map unavailable. Check your internet connection and reopen the map.'));
    },17000);
  }
  $('atlasLaunch').onclick=async()=>{
    if(active||state?.id!=='aurora'||!online)return;
    if(state.paused||!state.power||!state.brightness)
      return toast(tr('Włącz ekran, zwiększ jasność i wznów animację.','Turn on the display, raise brightness and resume playback.'));
    const s=active={id:null,key:null,ready:false,shown:false,relief:false,orbit:false,labels:true,
      names:[],busy:false,keep:false,pending:null,serial:0,ack:0,lastFrame:-100,lastAck:0,
      matches:[],cache:new Map(),abort:new AbortController()};
    s.spin=()=>spin(s);
    clearTimeout(pollTimer);++sequence;cancelFrames();
    put('atlasStatus',tr('Łączenie…','Connecting…'));status.classList.remove('live');
    put('atlasRate','64 × 64');put('atlasCoords','');
    address.placeholder=tr('Ulica, miasto lub współrzędne','Street, city or coordinates');
    loading(tr('Ładowanie mapy…','Loading map…'));
    $('atlasTrips').replaceChildren(...destinations.map(d=>button(tripName(d),()=>{
      if(!s.ready)return;cancelSearch(s);address.value='';locations(s,[d]);
    },'')));
    put('atlasGestures',matchMedia('(pointer:coarse)').matches?
      tr('Przesuwaj palcem. Dwoma palcami zmieniaj skalę, obrót i kąt widoku.',
         'Drag to pan. Pinch, twist or slide two fingers to zoom, rotate or tilt.'):
      tr('Przeciągnij, aby przesunąć. Rolka zmienia skalę. Przytrzymaj prawy przycisk i przeciągnij, żeby obrócić lub nachylić mapę.',
         'Drag to pan. Scroll to zoom. Right-drag to rotate or tilt. Click to mark a spot.'));
    controls(s);
    dialog.showModal();dialog.scrollTop=0;
    try{
      const answer=await request('atlas',{op:'start'});
      s.id=answer.id;
      if(active!==s)return release(s);
      s.key=new TextEncoder().encode(s.id);
      s.lastAck=performance.now();
      s.ping=setInterval(()=>heartbeat(s),2300);
      const [libre,style]=await Promise.all([
        import('./maplibre/maplibre-gl.mjs?deflate=1'),import('./atlas-style.js'),engineCSS()
      ]);
      if(active!==s)return;
      libre.setWorkerUrl(new URL('maplibre/maplibre-gl-worker.mjs?deflate=1',document.baseURI).href);
      s.style=style;
      connect(s,libre);
    }catch(error){
      if(active!==s)return;
      if(!s.id)return leave(s,error.message==='busy'?tr('Mapa jest już sterowana z innego urządzenia.','Another device is using the map.'):
        tr('Mapa jest niedostępna. Sprawdź wybraną scenę.','Map unavailable. Check the current scene.'));
      failed(s,tr('Mapa wymaga WebGL 2 i połączenia z internetem. Zamknij, by wrócić do lotu offline.',
                  'Maps require WebGL 2 and internet access. Close to return to the offline tour.'));
    }
  };
  $('atlasResume').onclick=()=>send({action:'restart'});
  $('atlasClose').onclick=()=>leave(active);
  dialog.addEventListener('cancel',e=>{e.preventDefault();leave(active)});
  window.addEventListener('pagehide',()=>leave(active));
  document.addEventListener('visibilitychange',()=>{
    if(!active)return;
    if(document.hidden){leave(active);return}
    heartbeat(active);
  });
  $('atlasInfo').onclick=()=>{
    const info=el('div',null,'stack atlasSource');
    const link=(name,url)=>{
      const a=el('a',name);a.href=url;a.target='_blank';a.rel='noopener noreferrer';
      return a;
    };
    info.append(el('p',tr(
      'Przeglądarka pobiera fragmenty mapy z OpenFreeMap i opcjonalnie dane terenu z AWS. Tylko wysłane zapytanie tekstowe trafia do Photon. Współrzędne obsługuje przeglądarka. Pi otrzymuje jedynie piksele. Przypięty obraz pozostaje w pamięci do zmiany sceny, wznowienia lotu lub restartu.',
      'The browser requests map tiles from OpenFreeMap and optional elevation tiles from AWS. Only submitted text searches go to Photon. Coordinates are parsed locally. The Pi receives pixels only. A pinned frame stays in memory until a scene change, a return to the tour or a restart.')),
      link('© OpenStreetMap contributors · ODbL','https://www.openstreetmap.org/copyright'),
      link('OpenFreeMap · © OpenMapTiles','https://openfreemap.org/'),
      link('Photon · komoot','https://photon.komoot.io/'),
      link('MapLibre GL JS 6.23.1 · BSD','maplibre/LICENSE.txt'),
      link('Natural Earth · offline','https://www.naturalearthdata.com/'),
      link('Mapzen terrain tiles · AWS Open Data','https://registry.opendata.aws/terrain-tiles/'),
      el('p','Terrain sources include ArcticDEM from DigitalGlobe imagery (NSF awards 1043681, 1559691 and 1542736), Geoscience Australia © Commonwealth of Australia 2017, offene Daten Österreichs © Digitales Geländemodell Österreich, Open Government Licence – Canada, EU-DEM using EU-funded Copernicus data, NOAA ETOPO1, INEGI Continental Relief 2016, © Land Information New Zealand and the New Zealand Government 2011, © Kartverket, © Environment Agency copyright and/or database right 2015, USGS 3DEP, GMTED2010 and SRTM.'),
      link('Data sources and licence details','https://github.com/tilezen/joerd/blob/master/docs/attribution.md'));
    modal(tr('Źródła i prywatność','Sources and privacy'),info);
  };
})();
