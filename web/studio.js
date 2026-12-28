'use strict';
// Original Clockpit glyphs. An extra row above and below holds Polish marks.
const letters={
  A:'EHHVHHH',B:'UHHUHHU',C:'FGGGGGF',D:'UHHHHHU',E:'VGGUGGV',F:'VGGUGGG',
  G:'FGGNHHF',H:'HHHVHHH',I:'E44444E',J:'72222IC',K:'HIKOKIH',L:'GGGGGGV',M:'HRLLHHH',
  N:'HPNLJHH',O:'EHHHHHE',P:'UHHUGGG',Q:'EHHHLID',R:'UHHUKIH',S:'FGGE11U',
  T:'V444444',U:'HHHHHHE',V:'HHHHHA4',W:'HHHLLLA',X:'HHA4AHH',Y:'HHA4444',Z:'V1248GV',
  0:'EHJLPHE',1:'4C4444E',2:'EH1248V',3:'U11E11U',4:'26AIV22',5:'VGGU11U',
  6:'EGGUHHE',7:'V112488',8:'EHHEHHE',9:'EHHF11E',
  '.':'0000004',',':'0000048','!':'4444404','?':'EH12404',':':'0400040',';':'0400048',
  '-':'000V000','_':'000000V','+':'004V400','/':'112448G','=':'00V0V00','*':'0LAEAL0',
  '<':'248G842','>':'8421248','(':'2488842',')':'8422248','"':'AA00000',"'":'4400000',
  '#':'AAVAVAA','%':'HP248JH','&':'CHIKLID','@':'EHNNNGF','♥':'0AVVVE4',' ':'0000000'
};
const marks={'Ą':'A','Ć':'C','Ę':'E','Ł':'L','Ń':'N','Ó':'O','Ś':'S','Ź':'Z','Ż':'Z'};

const workshop=(()=>{
  const colors=['#000000','#ff344e','#ff8445','#ffcf33','#fff39b','#8af252','#13c984','#26efdb',
                '#32baff','#3266ff','#815aff','#c66aff','#ff53c8','#ff9eb9','#b91965','#ffffff'];
  const templates=[['Serce','Heart'],['Rakieta','Rocket'],['Gwiazda','Star'],['Planeta','Planet']];
  function template(id){
    const sequence=[];
    for(let f=0;f<4;f++){
      const frame=new Array(256).fill(0);
      function dot(x,y,c){if(x>=0&&y>=0&&x<16&&y<16)frame[x+y*16]=c}
      function sparkle(x,y,c,big){
        dot(x,y,15);
        if(big)for(const [a,b] of [[1,0],[0,1],[-1,0],[0,-1]])dot(x+a,y+b,c);
      }
      function stamp(lines,x,y){
        lines.forEach((row,j)=>[...row].forEach((digit,i)=>{if(digit!=='.')dot(i+x,y+j,parseInt(digit,16))}));
      }
      if(id===0){
        if(f===0||f===2)stamp([
          '..ccc....ccc..','.cdfd1..1ddc1.','cdf111cc111111','cf111111111111','c111111111111e',
          '.11111111111e.','..111111111e..','...1111111e...','....11111e....','.....111e.....','......ee......'
        ],1,3);
        else stamp(['..ccc..ccc..','.cfd1cc1dc1.','cf1111111111','c1111111111e','.111111111e.','..1111111e..','...11111e...','....111e....','.....ee.....'],2,4);
        sparkle(2,2,3,f===1);sparkle(13,12,11,f===0||f===3);sparkle(4,13,3,f===2);
      }else if(id===1){
        const x=f===2?-1:0;
        stamp(['......111','....1ff11','...1ffff1','..fff98f1','.fff899f.','11fff8ff.','11bffff..','..bff11..','...111...'],5+x,1);
        stamp(['..43','..32','.3..','2...'],4+x,9);
        if(f%2===0)stamp(['..4..','.32..','21...'],1+x,11);
        sparkle(3,3,8,f===0);sparkle(12,12,11,f===1);dot(1,8,7);dot(7,14,2);
      }else if(id===2){
        stamp(['......33......','.....3443.....','.....3443.....','33333444333333','34444444444443',
          '.344444444443.','..34ee44ee43..','..3444444443..','..3433333343..','..3333333333..',
          '.333322223333.','.3322....2233.','.22........22.'],1,1);
        if(f===2){dot(5,7,4);dot(9,7,4)}
        sparkle(3,2,13,f===1);sparkle(13,2,7,f===3);sparkle(8,14,11,f===0);
      }else{
        for(let y=0;y<16;y++)for(let x=0;x<16;x++){
          const dx=x-7.5,dy=y-7.5,r=Math.hypot(dx,dy),v=dy+dx*.42;
          if(r<5.9)dot(x,y,r>5?9:[11,10,10,9,8,10][(Math.floor(10+v+Math.sin(x+f)*.6))%6]);
          if(Math.abs(Math.hypot(dx*.92,v*3)-7)<1&&(r>=5||v>0))dot(x,y,v>0?7:8);
        }
        sparkle(12,2,3,f===1);sparkle(2,13,13,f===3);dot(2,3,15);dot(13,12,15);
      }
      sequence.push(frame);
    }
    return sequence;
  }
  const patterns=templates.map((_,id)=>template(id));
  const copy=items=>items.map(item=>item.slice());
  const hex=n=>n.toString(16).padStart(6,'0');
  const rgb=color=>parseInt(color.slice(1),16);
  const blank=()=>new Uint32Array(4096);
  const toHex=pixels=>Array.from(pixels,hex).join('');
  const fromHex=s=>Uint32Array.from(s.match(/.{6}/g),digits=>parseInt(digits,16));
  const artwork=$('drawing'),ctx=artwork.getContext('2d',{alpha:false});
  function preset(index) {
    return patterns[index].map(source=>{
      const frame=blank();
      for(let i=0;i<4096;i++)frame[i]=rgb(colors[source[(i>>8)*16+((i%64)>>2)]]);
      return frame;
    });
  }
  let frames=preset(0),selected=0,toolName='pen',mirror=false,grid=false,stroke=null;
  let playing=false,timer,mode='media',undo=[],redo=[],keyboard=2080;
  let projects=get('designs',[]);
  const textMode=()=>mode==='text';
  const message=()=>$('message').value.trim().normalize('NFC').toUpperCase().replaceAll('❤','♥').replaceAll('\ufe0f','');
  function textFrame(text,ink,tick=0) {
    const chars=[...text],out=blank();
    const length=chars.length*12;
    let x=length<=64?(66-length)/2:64-(tick%(64+length));
    function dot(x,y){if(x>=0&&x<64)out[y*64+x]=ink}
    for(const ch of chars) {
      if(x>=64)break;
      if(x>=-10) {
        const glyph=letters[marks[ch]||ch]||letters['?'];
        const rows=[0,...[...glyph].map(c=>parseInt(c,32)),0];
        if('ĆŃÓŚŹ'.includes(ch))rows[0]=6;
        if(ch==='Ż')rows[0]=4;
        if(ch==='Ą'||ch==='Ę')rows[8]=2;
        for(let y=0;y<9;y++)for(let i=0;i<5;i++) {
          if(rows[y]&(16>>i))for(let dy=0;dy<2;dy++)for(let dx=0;dx<2;dx++)dot(x+i*2+dx,23+y*2+dy);
        }
        if(ch==='Ł')for(let i=0;i<=6;i++)dot(x+i,33-Math.round(i*4/6));
      }
      x+=12;
    }
    return out;
  }
  function show(frame,context=ctx) {
    const img=context.createImageData(64,64);
    for(let i=0,j=0;i<4096;i++,j+=4) {
      const n=frame[i];
      img.data[j]=n>>16;
      img.data[j+1]=(n>>8)&255;
      img.data[j+2]=n&255;
      img.data[j+3]=255;
    }
    context.putImageData(img,0,0);
  }
  function miniature(frame) {
    const c=canvas();show(frame,c.getContext('2d'));return c;
  }
  function draw() {
    show(textMode()?textFrame(message(),rgb($('ink').value),64):frames[selected]);
  }
  function refreshFrames() {
    $('frames').replaceChildren();
    frames.forEach((f,i)=>{
      const b=button(null,()=>{stop();selected=i;refreshFrames();draw()},'');
      b.append(miniature(f));label(b,tr('Klatka ','Frame ')+(i+1));
      pressed(b,i===selected);
      $('frames').append(b);
    });
    put('frameCount',frames.length+' / 4');
    $('duplicate').disabled=frames.length>=4;
    $('delete').disabled=frames.length===1;
    $('undo').disabled=!undo.length;
    $('redo').disabled=!redo.length;
  }
  function updateTiming() {
    for(const id of ['delay','duration']) {
      const input=$(id);
      document.querySelector('output[for='+id+']').textContent=id==='delay'?num(input.value/1000,2)+' s':duration(Number(input.value));
      slider(input);
    }
  }
  function updateText() {
    const chars=[...message()];
    const unknown=[...new Set(chars.filter(c=>!letters[c]&&!marks[c]))];
    put('textLength',chars.length+' / 96');
    const min=chars.length>5?Math.ceil((64+12*chars.length)/125)*5:5;
    $('duration').min=min;
    if(Number($('duration').value)<min)$('duration').value=min;
    updateTiming();
    put('textNote',unknown.length?tr('Zamiast tych znaków zobaczysz znak zapytania','These characters will appear as question marks')+' · '+unknown.join(' '):
      tr('Do pięciu znaków wyświetlimy pośrodku. Dłuższy tekst przewija się automatycznie.',
         'Up to five characters are centered. Longer text scrolls automatically.'));
  }
  function syncTools() {
    for(const b of all('[data-tool]'))pressed(b,b.dataset.tool===toolName);
    for(const b of all('#swatches button'))pressed(b,b.dataset.color===$('ink').value);
    pressed($('mirror'),mirror);pressed($('grid'),grid);
    $('canvasBox').classList.toggle('grid',grid&&!textMode()&&!playing);
  }
  function localize() {
    const media=mode==='media';
    $('mediaEditor').hidden=!media;
    $('artEditor').hidden=$('playArt').hidden=media;
    pressed($('mediaMode'),media);
    if(media)mediaStudio.localize();
    $('pixelControls').hidden=$('drawingTools').hidden=textMode();
    $('textControls').hidden=!textMode();
    pressed($('textMode'),textMode());
    pressed($('pixelsMode'),mode==='pixels');
    artwork.tabIndex=textMode()?-1:0;
    artwork.style.touchAction=textMode()?'pan-y':'none';
    $('cursor').hidden=true;
    if(textMode())updateText();
    else {$('duration').min=5;updateTiming()}
    syncTools();refreshFrames();draw();
    label($('playArt'),playing?tr('Zatrzymaj','Stop'):tr('Odtwórz','Play'));
  }
  function stop(background=false) {
    mediaStudio.stop(background===true);
    if(!playing)return;
    clearTimeout(timer);
    playing=false;
    icon($('playArt'),'play');
    label($('playArt'),tr('Odtwórz','Play'));
    syncTools();draw();
  }
  function play() {
    if(playing)return stop();
    if(!valid())return;
    playing=true;
    icon($('playArt'),'stop');
    label($('playArt'),tr('Zatrzymaj','Stop'));
    syncTools();
    $('cursor').hidden=true;
    const start=performance.now(),text=message(),ink=rgb($('ink').value);
    function animate() {
      const interval=textMode()?40:Number($('delay').value);
      const n=Math.floor((performance.now()-start)/interval);
      show(textMode()?textFrame(text,ink,n):frames[n%frames.length]);
      timer=setTimeout(animate,Math.max(8,interval-((performance.now()-start)%interval)));
    }
    animate();
  }
  function valid() {
    if(textMode()&&(!message()||[...message()].length>96)) {
      toast(tr('Wpisz od 1 do 96 znaków','Enter 1 to 96 characters'));$('message').focus();return false;
    }
    return true;
  }
  for(const name of ['media','pixels','text'])
    $(name+'Mode').onclick=()=>{stop();mode=name;localize()};
  $('message').oninput=()=>{stop();updateText();draw()};
  $('playArt').onclick=play;
  $('duration').oninput=updateTiming;
  $('delay').oninput=()=>{stop();updateTiming()};
  function changeInk(value) {
    stop();
    $('ink').value=value;
    if(['drop','erase'].includes(toolName))toolName='pen';
    syncTools();
    if(textMode())draw();
  }
  for(const color of ['#ff7848','#ff355d','#ffd44d','#5dde90','#26eddd','#39acff','#6257ff','#b366ff','#ff62c2','#ffffff']) {
    const b=button(null,()=>changeInk(color),'');
    b.style.setProperty('--color',color);b.dataset.color=color;
    label(b,color);$('swatches').append(b);
  }
  $('ink').oninput=e=>changeInk(e.target.value);
  $('mirror').onclick=()=>{mirror=!mirror;syncTools()};
  $('grid').onclick=()=>{grid=!grid;syncTools()};
  for(const b of all('[data-tool]'))b.onclick=()=>{stop();toolName=b.dataset.tool;syncTools()};
  const snapshot=()=>({frames:copy(frames),selected});
  function remember() {
    stop();
    undo.push(snapshot());
    if(undo.length>48)undo.shift();
    redo=[];
  }
  function restore(from,to) {
    if(!from.length)return;
    stop();to.push(snapshot());
    ({frames,selected}=from.pop());
    localize();
  }
  $('undo').onclick=()=>restore(undo,redo);
  $('redo').onclick=()=>restore(redo,undo);
  $('duplicate').onclick=()=>{
    if(frames.length>=4)return;
    remember();frames.splice(selected,0,frames[selected].slice());selected++;localize();
  };
  $('delete').onclick=()=>{
    if(frames.length===1)return;
    remember();frames.splice(selected,1);selected=Math.min(selected,frames.length-1);localize();
  };
  $('clear').onclick=()=>{remember();frames[selected].fill(0);localize()};
  function replace(next) {
    remember();frames=next;selected=0;mode='pixels';localize();
  }
  $('newDesign').onclick=()=>{
    const options=templates.map((names,i)=>{
      const b=button(tr(...names),()=>{replace(preset(i));closeModal()});
      const c=miniature(preset(i)[0]);c.style.width='42px';b.prepend(c);return b;
    });
    modal(tr('Nowy projekt','New design'),
      button(tr('Pusta matryca','Blank canvas'),()=>{replace([blank()]);closeModal()},'primary','plus'),...options);
  };
  // Flood fill uses a stack so large single-color areas do not consume the call stack.
  function fill(index,color) {
    const f=frames[selected],base=f[index],stack=[index];
    if(color===base)return;
    while(stack.length) {
      const i=stack.pop();
      if(f[i]!==base)continue;
      f[i]=color;
      if(i%64>0)stack.push(i-1);
      if(i%64<63)stack.push(i+1);
      if(i>=64)stack.push(i-64);
      if(i<4032)stack.push(i+64);
    }
  }
  function stamp(index,color,bucket=false) {
    const cx=index%64,cy=index>>6;
    if(bucket) {
      fill(index,color);
      if(mirror)fill(cy*64+63-cx,color);
      return;
    }
    const r=(Number($('brush').value)-1)/2;
    for(let y=Math.max(0,cy-r);y<=Math.min(63,cy+r);y++)for(let x=Math.max(0,cx-r);x<=Math.min(63,cx+r);x++){
      if((x-cx)**2+(y-cy)**2>(r+.4)**2)continue;
      frames[selected][y*64+x]=color;
      if(mirror)frames[selected][y*64+63-x]=color;
    }
  }
  function cell(e) {
    const b=artwork.getBoundingClientRect();
    const pixel=n=>Math.min(63,Math.max(0,Math.floor(n*64)));
    return pixel((e.clientX-b.left)/b.width)+64*pixel((e.clientY-b.top)/b.height);
  }
  function begin(index,right) {
    stop();
    if(toolName==='drop'&&!right){changeInk('#'+hex(frames[selected][index]));return}
    remember();
    const color=right||toolName==='erase'?0:rgb($('ink').value);
    stamp(index,color,toolName==='bucket'&&!right);
    draw();
    return {index,color};
  }
  artwork.oncontextmenu=e=>e.preventDefault();
  artwork.onpointerdown=e=>{
    if(textMode()||!e.isPrimary||stroke)return;
    e.preventDefault();
    $('cursor').hidden=true;
    artwork.setPointerCapture(e.pointerId);
    stroke=begin(cell(e),e.button===2);
    if(toolName==='bucket'){stroke=null;refreshFrames()}
  };
  artwork.onpointermove=e=>{
    if(!stroke||!e.isPrimary)return;
    const target=cell(e),x=stroke.index%64,y=stroke.index>>6;
    const dx=target%64-x,dy=(target>>6)-y;
    const n=Math.max(Math.abs(dx),Math.abs(dy));
    for(let i=1;i<=n;i++)stamp(Math.round(x+i*dx/n)+64*Math.round(y+i*dy/n),stroke.color);
    stroke.index=target;
    draw();
  };
  function end(e) {if(e.isPrimary&&stroke){stroke=null;refreshFrames()}}
  artwork.onpointerup=artwork.onlostpointercapture=artwork.onpointercancel=end;
  function cursor() {
    $('cursor').hidden=textMode();
    $('cursor').style.left=(keyboard%64)*100/64+'%';
    $('cursor').style.top=(keyboard>>6)*100/64+'%';
  }
  artwork.onfocus=cursor;
  artwork.onblur=()=>$('cursor').hidden=true;
  artwork.onkeydown=e=>{
    const d={ArrowLeft:-1,ArrowRight:1,ArrowUp:-64,ArrowDown:64,' ':0};
    if(textMode()||!Object.hasOwn(d,e.key))return;
    e.preventDefault();
    keyboard=Math.max(0,Math.min(4095,keyboard+d[e.key]));
    cursor();
    if(e.key===' '){begin(keyboard,e.shiftKey);refreshFrames()}
  };
  $('fromClock').onclick=async()=>{
    try {
      const bytes=await request('frame',null,true);
      // Device preview includes physical rotation. Undo it before sending the design back.
      const f=blank();
      for(let i=0;i<4096;i++){
        const x=i%64,y=i>>6;
        const dest=state.rotation===90?(63-x)*64+y:state.rotation===180?4095-i:state.rotation===270?x*64+63-y:i;
        f[dest]=(bytes[i*3]<<16)|(bytes[i*3+1]<<8)|bytes[i*3+2];
      }
      replace([f]);
    }catch{toast(tr('Nie udało się pobrać klatki','Could not fetch frame'))}
  };

  function resize(source,width,height) {
    const c=canvas(),context=c.getContext('2d',{alpha:false});
    context.imageSmoothingQuality='high';
    const size=Math.min(width,height);
    context.drawImage(source,(width-size)/2,(height-size)/2,size,size,0,0,64,64);
    const bytes=context.getImageData(0,0,64,64).data;
    const frame=blank();
    for(let i=0;i<4096;i++)frame[i]=(bytes[i*4]<<16)|(bytes[i*4+1]<<8)|bytes[i*4+2];
    return frame;
  }
  // GIF decoding works over local HTTP as well as HTTPS. Only four frames are retained.
  function readGIF(buf) {
    let pos=6;
    function check(ok){if(!ok)throw Error('GIF')}
    function byte(){check(pos<buf.length);return buf[pos++]}
    function word(){return byte()|(byte()<<8)}
    function table(flags) {
      const table=[];
      for(let n=0;n<2<<(flags&7);n++)table.push((byte()<<16)|(byte()<<8)|byte());
      return table;
    }
    function blocks() {
      const data=[];
      for(let n=byte();n;n=byte()) {
        check(pos+n<=buf.length);
        data.push(buf.subarray(pos,pos+n));pos+=n;
      }
      const result=new Uint8Array(data.reduce((s,d)=>s+d.length,0));
      let i=0;for(const part of data){result.set(part,i);i+=part.length}
      return result;
    }
    function decode(bits,data,size) {
      check(bits>=2&&bits<=8);
      const clear=1<<bits,stop=clear+1,dst=new Uint8Array(size);
      let codes=[],width=bits+1,previous=null,bit=0,written=0;
      while(bit+width<=data.length*8&&written<size) {
        const at=bit>>3;
        const code=((data[at]|(data[at+1]<<8)|(data[at+2]<<16))>>(bit%8))&((1<<width)-1);
        bit+=width;
        if(code===stop)break;
        if(code===clear) {codes=[];previous=null;width=bits+1;continue}
        let entry=code<clear?[code]:codes[code-stop-1];
        if(!entry&&previous&&code===codes.length+stop+1)entry=previous.concat(previous[0]);
        check(entry&&written+entry.length<=size);
        dst.set(entry,written);written+=entry.length;
        if(previous&&codes.length+stop+1<4096) {
          codes.push(previous.concat(entry[0]));
          if(codes.length+stop+1===1<<width&&width<12)width++;
        }
        previous=entry;
      }
      check(written===size);
      return dst;
    }
    const width=word(),height=word(),flags=byte();
    check(width&&height&&width*height<=8388608&&width<=8192&&height<=8192);
    const bg=byte();byte();
    const global=flags&128?table(flags):[];
    let transparent=-1,disposal=0,delay=0;
    const image=new Uint32Array(width*height),result=[];
    while(pos<buf.length&&result.length<4) {
      const type=byte();
      if(type===59)break;
      if(type===33) {
        const label=byte(),data=blocks();
        if(label===249) {
          disposal=(data[0]>>2)&7;transparent=data[0]&1?data[3]:-1;
          if(!result.length)delay=(data[1]+256*data[2])*10;
        }
        continue;
      }
      check(type===44);
      const x0=word(),y0=word(),w=word(),h=word(),options=byte();
      check(w&&h&&x0+w<=width&&y0+h<=height);
      const palette=options&128?table(options):global;
      const indices=decode(byte(),blocks(),w*h);
      const restore=disposal===3?image.slice():null;
      const passes=options&64?[[0,8],[4,8],[2,4],[1,2]]:[[0,1]];
      let index=0;
      for(const [first,step] of passes)for(let y=first;y<h;y+=step)for(let x=0;x<w;x++){
        const color=indices[index++];
        if(color!==transparent)image[(y+y0)*width+x+x0]=palette[color];
      }
      const frame=blank(),side=Math.min(width,height);
      for(let i=0;i<4096;i++) {
        const x=Math.floor((width-side)/2+(i%64+.5)*side/64);
        const y=Math.floor((height-side)/2+((i>>6)+.5)*side/64);
        frame[i]=image[y*width+x];
      }
      result.push(frame);
      if(restore)image.set(restore);
      if(disposal===2)for(let y=y0;y<y0+h;y++)
        image.fill(transparent<0?global[bg]||0:0,y*width+x0,y*width+x0+w);
      transparent=-1;disposal=0;
    }
    check(result.length);
    if(delay)$('delay').value=Math.min(3000,Math.max(100,delay));
    return result;
  }
  $('fromFile').onclick=()=>$('artFile').click();
  $('artFile').onchange=async e=>{
    const file=e.target.files[0];e.target.value='';
    if(!file)return;
    if(file.size>8*1024*1024)return toast(tr('Maksymalny rozmiar to 8 MiB','Maximum size is 8 MiB'));
    let bitmap;
    try {
      $('fromFile').disabled=true;
      if(file.type==='image/gif'||/\.gif$/i.test(file.name))replace(readGIF(new Uint8Array(await file.arrayBuffer())));
      else {
        bitmap=await createImageBitmap(file);
        replace([resize(bitmap,bitmap.width,bitmap.height)]);
      }
    }catch{toast(tr('Nie udało się odczytać obrazu','Could not decode image'))}
    finally{bitmap?.close();$('fromFile').disabled=false}
  };

  function gifFrame(bytes,frame,delay) {
    // Exact local palette for pixel art. Color-rich photographs use 3/3/2-bit RGB.
    const palette=[...new Set(frame)],map=new Map(palette.map((c,i)=>[c,i]));
    const exact=palette.length<=256;
    bytes.push(33,249,4,4,delay&255,delay>>8,0,0,44,0,0,0,0,64,0,64,0,135);
    for(let i=0;i<256;i++){
      const c=palette[i]||0;
      if(exact)bytes.push(c>>16,(c>>8)&255,c&255);
      else bytes.push(Math.round((i>>5)*255/7),Math.round(((i>>2)&7)*255/7),(i&3)*85);
    }
    bytes.push(8);
    const stream=[],codes=new Map();
    let data=0,used=0,width=9,next=258,prefix=-1;
    function write(code) {
      data|=code<<used;used+=width;
      while(used>=8){stream.push(data&255);data>>>=8;used-=8}
      if(next===(1<<width)&&width<12)width++;
    }
    write(256);
    for(const c of frame) {
      const index=exact?map.get(c):((c>>16)&224)|((c>>11)&28)|((c>>6)&3);
      if(prefix<0){prefix=index;continue}
      const pair=prefix*256+index,code=codes.get(pair);
      if(code!==undefined){prefix=code;continue}
      write(prefix);
      if(next<4096)codes.set(pair,next++);
      else{write(256);width=9;next=258;codes.clear()}
      prefix=index;
    }
    write(prefix);write(257);
    if(used)stream.push(data&255);
    for(let i=0;i<stream.length;i+=255)bytes.push(Math.min(255,stream.length-i),...stream.slice(i,i+255));
    bytes.push(0);
  }
  $('gif').onclick=async()=>{
    if(!valid())return;
    const text=textMode()?message():'',ink=rgb($('ink').value),source=copy(frames);
    const count=text?([...text].length>5?[...text].length*12+64:1):source.length;
    const delay=text?4:Math.round(Number($('delay').value)/10);
    const chars=s=>Array.from(s,c=>c.charCodeAt(0));
    const bytes=[...chars('GIF89a'),64,0,64,0,112,0,0];
    if(count>1)bytes.push(33,255,11,...chars('NETSCAPE2.0'),3,1,0,0,0);
    $('gif').disabled=true;
    try {
      for(let i=0;i<count;i++) {
        gifFrame(bytes,text?textFrame(text,ink,i):source[i],delay);
        if(i%20===19)await new Promise(resolve=>setTimeout(resolve,0));
      }
      bytes.push(59);
      download(new Uint8Array(bytes),'Clockpit-studio.gif','image/gif');
    } finally {$('gif').disabled=false}
  };

  function packet() {
    const duration=Number($('duration').value);
    if(textMode())return {text:message(),color:$('ink').value,duration};
    return {frames:frames.map(toHex),delay_ms:Number($('delay').value),duration};
  }
  $('sendArt').onclick=async()=>{
    if(!valid())return;
    $('sendArt').disabled=true;
    try{
      if(await send(packet(),'studio')){
        go('home');
        toast(tr('Wysłano na matrycę','Sent to display'));
      }
    }finally{$('sendArt').disabled=!online}
  };
  $('saveDesign').onclick=()=>{
    if(!valid())return;
    const data=packet();
    nameDialog(tr('Zapisz projekt','Save design'),data.text?.slice(0,32)||tr('Projekt ','Design ')+(projects.length+1),name=>{
      const next=[{name,...data},...projects.filter(p=>p.name!==name)].slice(0,12);
      if(save('designs',next)){projects=next;toast(tr('Zapisano na tym urządzeniu','Saved on this device'))}
    });
  };
  function openProject(p) {
    stop();
    if(p.text) {
      mode='text';$('message').value=p.text;$('ink').value=p.color;
    }else{
      replace(p.frames.map(fromHex));
      $('delay').value=p.delay_ms;
    }
    $('duration').value=p.duration;
    localize();closeModal();
  }
  function list() {
    const rows=projects.map(p=>{
      const row=el('div',null,'row project');
      const b=button(null,()=>openProject(p),'');
      const img=p.text?textFrame(p.text,rgb(p.color),64):fromHex(p.frames[0]);
      b.append(miniature(img),el('span',p.name));
      row.append(b,tool('trash',tr('Usuń projekt','Delete design'),()=>{
        const next=projects.filter(item=>item!==p);
        if(save('designs',next))projects=next;
        list();
      }));
      return row;
    });
    const saved=el('div',null,'stack');
    modal(tr('Moje projekty','My designs'),el('p',tr('Ta przeglądarka przechowuje do 12 zdjęć lub filmów oraz 12 ostatnich projektów pikseli i tekstu.',
      'This browser stores up to 12 photos or videos and your 12 most recent pixel and text designs.')),saved,...rows);
    mediaStudio.list(saved);
  }
  $('projects').onclick=list;
  function editRGB(bytes) {
    stop();
    const next=blank();
    for(let i=0;i<4096;i++)next[i]=(bytes[i*3]<<16)|(bytes[i*3+1]<<8)|bytes[i*3+2];
    replace([next]);
  }
  return {localize,stop,editRGB};
})();
