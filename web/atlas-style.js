// The canvas is shared with the LED encoder. Street names and controls
// are painted above it on the phone and never enter the 64 by 64 image.
export function atlasStyle(){
  const zoom=(...stops)=>['interpolate',['linear'],['zoom'],...stops];
  const kind=(...classes)=>['in',['get','class'],['literal',classes]];
  const geometry=(id,type,layer,paint,extra={})=>({
    id,type,source:'streets','source-layer':layer,paint,...extra
  });
  const fill=(id,layer,color,filter,minzoom=0)=>geometry(id,'fill',layer,{'fill-color':color},
    filter?{filter,minzoom}:{minzoom});
  const line=(id,layer,color,width,filter,minzoom=0)=>geometry(id,'line',layer,
    {'line-color':color,'line-width':width},
    {minzoom,layout:{'line-cap':'round','line-join':'round'},...(filter?{filter}:{})});
  const high=kind('motorway','trunk','primary'),middle=kind('secondary','tertiary');
  const low=kind('minor','service','track','street','unclassified','residential');
  const height=['max',0,['to-number',['get','render_height'],0]];
  return {
    version:8,
    projection:{type:'globe'},
    transition:{duration:200,delay:0},
    light:{anchor:'viewport',position:[1.2,225,38],color:'#fff6ea',intensity:.52},
    sources:{streets:{type:'vector',url:'https://tiles.openfreemap.org/planet'}},
    layers:[
      {id:'ground',type:'background',paint:{'background-color':zoom(2,'#44b78d',7,'#287d74',10,'#224856',14,'#14283c',17,'#162334')}},
      fill('ice','landcover','#aad9e4',kind('ice'),1),
      fill('woods','landcover',zoom(5,'#208965',10,'#056550',15,'#0c825d'),kind('wood','forest'),4),
      fill('meadows','landcover','#338966',kind('grass','farmland'),9),
      fill('rock','landcover','#687579',kind('rock','sand'),6),
      fill('city','landuse',zoom(6,'#7db197',11,'#385168',15,'#203044'),kind('residential','commercial','retail','industrial'),6),
      fill('gardens','landuse','#167d58',kind('park','garden','grass','cemetery','recreation_ground','pitch'),10),
      fill('parks','park','#09775b',kind('nature_reserve','park','national_park'),11),
      fill('lake','water',zoom(0,'#0b2f6d',7,'#084d9a',13,'#0866c5',16,'#087acb')),
      line('shore','water','#35beec',zoom(0,1.1,4,1.65,7,1.8,13,2.2,16,3.8)),
      line('rivers','waterway','#28abeb',zoom(4,.6,9,1.7,14,3,17,5),kind('river','canal'),5),
      line('borders','boundary',zoom(3,'#b5e3ba',7,'#cbf3d9',12,'#ba9bca'),
        zoom(1,.7,6,1.8,11,2.4),['all',['==',['get','admin_level'],2],['!=',['get','maritime'],1]]),
      line('paths','transportation','#627e8c',zoom(15,.7,18,3),kind('path','pedestrian'),15),
      line('rail','transportation','#906493',zoom(11,.8,15,2,18,4),kind('rail','transit'),11),
      line('side-streets','transportation','#97b8c5',zoom(12,.6,14,1.9,16,3.9,18,10,20,25),low,12),
      line('district-roads','transportation','#ffe2a2',zoom(9,.75,12,1.9,14,3.3,16,5.6,18,12,20,30),middle,9),
      line('main-casing','transportation','#522936',zoom(6,1,10,3.6,13,5.9,16,10.6,19,25),high,6),
      line('main-roads','transportation','#ff9745',zoom(6,1.1,10,2.4,13,4,16,7.7,19,21),high,6),
      fill('roofs','building','#648198',null,14),
      line('facades','building','#345066',zoom(14,.45,18,1.6),null,14),
      geometry('towers','fill-extrusion','building',{
        'fill-extrusion-color':['interpolate',['linear'],height,0,'#7d9bb5',11,'#98c3ce',30,'#69ccdf',
          60,'#2fcde3',112,'#ffb56a',225,'#ffe7a7'],
        'fill-extrusion-height':zoom(14,0,15.7,height),
        'fill-extrusion-base':zoom(14,0,15.7,['max',0,['to-number',['get','render_min_height'],0]])
      },{minzoom:14,filter:['!=',['get','hide_3d'],true]})
    ]
  };
}

export function terrain(map,on){
  if(on){
    if(!map.getSource('relief')){
      map.addSource('relief',{type:'raster-dem',encoding:'terrarium',tileSize:256,
        tiles:['https://elevation-tiles-prod.s3.amazonaws.com/terrarium/{z}/{x}/{y}.png'],
        minzoom:0,maxzoom:12});
    }
    map.setTerrain({source:'relief',exaggeration:1.28});
    if(!map.getLayer('slopes')){
      map.addLayer({id:'slopes',type:'hillshade',source:'relief',paint:{
        'hillshade-highlight-color':'#ffffff','hillshade-shadow-color':'#081638',
        'hillshade-accent-color':'#265977','hillshade-exaggeration':.68
      }},'lake');
    }
  }else if(map.getSource('relief')){
    map.setTerrain(null);
    if(map.getLayer('slopes'))map.removeLayer('slopes');
    map.removeSource('relief');
  }
}
