// Página de control que sirve el Arduino en "/" (control, emparejamiento y ajustes)
#pragma once

static const char PAGINA_HTML[] = R"HTML(<!doctype html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Robotito</title>
<style>
:root{--bg:#0f1115;--card:#1a1d24;--txt:#e8eaf0;--sub:#9aa1ad;--acc:#4fd1c5;--err:#ff9b6b}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,sans-serif;background:var(--bg);color:var(--txt);padding:16px;max-width:520px;margin:auto}
h1{font-size:22px;margin:4px 0 2px}p{color:var(--sub);margin:0 0 16px;font-size:14px;line-height:1.4}
.grid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
button{background:var(--card);color:var(--txt);border:1px solid #2a2f3a;border-radius:12px;padding:12px 4px;font-size:14px;cursor:pointer}
button span{display:block;font-size:24px;margin-bottom:4px}
button.on{border-color:var(--acc);box-shadow:0 0 0 1px var(--acc) inset}
button.prim{background:var(--acc);color:#062b28;border:0;font-weight:600}
h2{font-size:15px;margin:20px 0 8px;color:var(--sub);font-weight:600}
#pad{width:100%;aspect-ratio:2/1;background:var(--card);border:1px solid #2a2f3a;border-radius:12px;position:relative;touch-action:none}
#dot{position:absolute;width:18px;height:18px;border-radius:50%;background:var(--acc);left:50%;top:50%;transform:translate(-50%,-50%)}
.row{display:flex;gap:8px}.row>*{flex:1}
input,select{width:100%;padding:12px;border-radius:12px;border:1px solid #2a2f3a;background:var(--card);color:var(--txt);font-size:15px}
input[type=range]{padding:0;accent-color:var(--acc)}
.tabs{display:flex;gap:8px;margin:12px 0}.tabs button{flex:1}
.caja{background:var(--card);border:1px solid #2a2f3a;border-radius:14px;padding:14px;margin:10px 0}
.caja p{margin:6px 0 10px}.err{color:var(--err)}small{color:var(--sub)}
#par{display:none}
</style></head><body>
<h1 id="tit">Robotito</h1><p id="st">Conectando…</p>

<div id="par" class="caja">
<h2 style="margin-top:0">Empareja este equipo</h2>
<p>Para que nadie más en la red pueda controlar a Robotito, escribe el código que aparecerá en su pantalla.</p>
<button class="prim" id="pc" style="width:100%">Mostrar código en Robotito</button>
<div class="row" style="margin-top:10px"><input id="pin" inputmode="numeric" maxlength="7" placeholder="123 456"><button id="pe">Emparejar</button></div>
<p id="pm"></p>
</div>

<div id="app" style="display:none">
<div class="tabs"><button id="t1" class="on">Control</button><button id="t2">Ajustes</button></div>
<div id="ctl">
<div class="grid" id="g"></div>
<h2>Secuencias</h2>
<div class="grid" id="sq"></div>
<h2>Mirar (toca o arrastra)</h2>
<div id="pad"><div id="dot"></div></div>
<h2>Acciones</h2>
<div class="row"><button id="bl">Parpadear</button><button id="au">Modo auto: no</button><button id="so">Sonido: sí</button></div>
<h2>Volumen <span id="vv"></span></h2>
<input type="range" id="vol" min="1" max="100" value="30">
<h2>Pantalla de la boca</h2>
<input id="msg" maxlength="52" placeholder="Escribe un mensaje…" style="margin-bottom:8px">
<div class="row"><button id="mo">Mostrar</button><button id="di">Decir</button><button id="bo">Borrar</button></div>
<h2>Brillo <span id="bv"></span></h2>
<input type="range" id="bri" min="5" max="100" value="80">
</div>

<div id="cfg" style="display:none">
<div class="caja"><h2 style="margin-top:0">Modo noche</h2>
<p>Sin sonido y con las pantallas tenues (cuida las pantallas de los ojos).</p>
<label><input type="checkbox" id="no" style="width:auto"> Activado</label>
<div class="row" style="margin-top:8px"><select id="nd"></select><select id="nh"></select></div>
<p id="hz"></p></div>

<div class="caja"><h2 style="margin-top:0">Estilo de los ojos</h2>
<p>«Dibujo»: ojos con globo, pupila y cejas (te siguen con la cámara) y boca a color con dientes y lengua. «Clásico»: el bloque redondeado y la boca de LEDs originales.</p>
<select id="est"><option value="1">Dibujo</option><option value="0">Clásico</option></select></div>

<div class="caja"><h2 style="margin-top:0">Reacciones</h2>
<p>Robotito avisa con cara, mensaje y sonido cuando la pieza está fría, calurosa, seca o húmeda, y cuando el WiFi empeora. Nunca de noche ni mientras duerme.</p>
<label><input type="checkbox" id="rc" style="width:auto"> Al clima</label><br>
<label><input type="checkbox" id="rw" style="width:auto"> Al WiFi</label><br>
<label><input type="checkbox" id="rs" style="width:auto"> Con sonido</label>
<p style="margin-top:10px">Límites (°C y %):</p>
<div class="row"><label>Frío bajo <input id="tf" type="number" step="0.5"></label><label>Calor sobre <input id="tc" type="number" step="0.5"></label></div>
<div class="row"><label>Ideal desde <input id="ti1" type="number" step="0.5"></label><label>hasta <input id="ti2" type="number" step="0.5"></label></div>
<div class="row"><label>Seca bajo <input id="hs" type="number"></label><label>Húmeda sobre <input id="hh" type="number"></label></div>
<div class="row"><label>Corregir sensor <input id="ta" type="number" step="0.1" placeholder="ej. -1.5"></label><button id="gr">Guardar</button></div>
<p>Si su temperatura no coincide con un termómetro de la pieza, pon la diferencia en «Corregir sensor».</p>
<div class="row"><select id="pr"><option value="frio">Probar: frío</option><option value="ideal">Probar: ideal</option><option value="calor">Probar: calor</option><option value="almuerzo">Probar: calor post-almuerzo</option><option value="seca">Probar: aire seco</option><option value="humeda">Probar: calor húmedo</option><option value="quieto">Probar: frío y quieto</option><option value="wifi_regular">Probar: WiFi regular</option><option value="wifi_mala">Probar: WiFi mala</option><option value="wifi_muy_mala">Probar: WiFi muy mala</option><option value="wifi_buena">Probar: WiFi buena otra vez</option><option value="sin_wifi">Probar: sin WiFi</option></select><button id="pb">Probar</button></div></div>

<div class="caja"><h2 style="margin-top:0">Nombre en la red</h2>
<p>Así lo abres: <b id="url"></b></p>
<div class="row"><input id="nom" autocapitalize="none"><button id="gn">Guardar</button></div></div>

<div class="caja"><h2 style="margin-top:0">Altitud</h2>
<p>Si la sabes, Robotito muestra la presión a nivel del mar (la de los pronósticos).</p>
<div class="row"><input id="alt" type="number" placeholder="metros (ej. 100)"><button id="ga">Guardar</button></div></div>

<div class="caja"><h2 style="margin-top:0">Calibrar movimiento</h2>
<p id="ip">Para que mire hacia el lado correcto al inclinarlo.</p>
<button id="i0" style="width:100%">Empezar</button></div>

<div class="caja"><h2 style="margin-top:0">Alertas desde Make</h2>
<p>Make (u otro servicio) envía <b>POST /alerta</b> con este token en la cabecera <b>X-Robotito-Token</b>. Solo sirve para alertas.</p>
<div class="row"><input id="tka" readonly placeholder="Pulsa Ver"><button id="vta">Ver</button><button id="nta">Generar otro</button></div>
<button id="pra" style="width:100%;margin-top:8px">Probar una alerta</button></div>

<div class="caja"><h2 style="margin-top:0">Actualizar programa</h2>
<p>Elige el archivo <b>.bin</b> de la nueva versión. Versión actual: <b id="ver"></b></p>
<input type="file" id="bin" accept=".bin"><button id="up" style="width:100%;margin-top:8px">Actualizar</button>
<p id="upm"></p></div>

<div class="caja"><h2 style="margin-top:0">Más</h2>
<div class="row"><button id="cw">Cambiar WiFi</button><button id="ol">Olvidar equipos</button><button id="rs">Reiniciar</button></div>
<p id="inf" style="margin-top:10px"></p></div>
</div>
</div>

<script>
const $=id=>document.getElementById(id);
let K=localStorage.getItem('rk')||'',estado={};
function api(u,o){o=o||{};o.headers=Object.assign({'X-Robotito-Token':K},o.headers||{});
 return fetch(u,o).then(r=>{if(r.status==401){emparejar();throw new Error('emparejar')}return r.json()})}
function emparejar(){$('par').style.display='block';$('app').style.display='none';$('st').textContent='Falta emparejar este equipo'}
$('pc').onclick=()=>fetch('/emparejar/pedir').then(r=>r.json()).then(d=>{if(d.error){$('pm').className='err';$('pm').textContent=d.error;return}$('pm').className='';$('pm').textContent='Mira la pantalla de Robotito.';$('pin').focus()});
$('pe').onclick=()=>fetch('/emparejar?pin='+encodeURIComponent($('pin').value)).then(r=>r.json()).then(d=>{
 if(d.token){K=d.token;localStorage.setItem('rk',K);$('par').style.display='none';iniciar()}else{$('pm').className='err';$('pm').textContent=d.error}});

const E=[["esperando","👀"],["pensando","🤔"],["durmiendo","😴"],["feliz","😊"],["triste","😢"],["enojado","😠"],["sorprendido","😲"],["confundido","😕"],["cansado","🥱"],["guino","😉"],["enamorado","😍"],["mareado","😵‍💫"],["risa","😆"],["emocionado","🤩"],["ko","😵"],["aburrido","😑"],["concentrado","🧐"],["timido","😳"],["esceptico","🤨"],["asustado","😨"],["llorando","😭"],["preocupado","😟"],["furioso","🤬"]];
const S=[["idea","💡"],["despertar","⏰"],["alrededor","🔄"],["enamorarse","💘"]];
function pintar(s){if(!s||s.error)return;estado=s;$('tit').textContent='Robotito · '+s.nombre;
 $('st').textContent=s.expresion+(s.secuencia?' · secuencia '+s.secuencia:'')+(s.auto?' (auto)':'')+(s.hora?' · '+s.hora:'')+(s.noche?' · modo noche':'');
 document.querySelectorAll('[data-e]').forEach(b=>b.classList.toggle('on',b.dataset.e==s.expresion));
 $('au').textContent='Modo auto: '+(s.auto?'sí':'no');$('au').classList.toggle('on',s.auto);
 $('so').textContent='Sonido: '+(s.sonido?'sí':'no');$('so').classList.toggle('on',s.sonido);
 if(document.activeElement!==$('vol')){$('vol').value=s.volumen;$('vv').textContent=s.volumen+'%'}
 if(document.activeElement!==$('bri')){$('bri').value=s.brillo;$('bv').textContent=s.brillo+'%'}
 $('ver').textContent=s.version;
 $('inf').textContent='Versión '+s.version+' · IP '+s.ip+' · memoria libre '+s.memoria_libre+' B · ojos '+s.ojos.khz_izq+'/'+s.ojos.khz_der+' kHz · reparaciones '+s.ojos.reparaciones_izq+'/'+s.ojos.reparaciones_der+(s.ajustes_guardables?'':' · ¡los ajustes no se guardan!')}
let ocupado=false,pendiente=null;
function pedir(u){if(ocupado){pendiente=u;return}ocupado=true;
 api(u).then(pintar).catch(e=>{if(e.message!='emparejar')$('st').textContent='Sin conexión con Robotito'})
 .finally(()=>{ocupado=false;if(pendiente){const p=pendiente;pendiente=null;pedir(p)}})}
E.forEach(([n,i])=>{const b=document.createElement('button');b.dataset.e=n;b.innerHTML='<span>'+i+'</span>'+n;b.onclick=()=>pedir('/e/'+n);$('g').appendChild(b)});
S.forEach(([n,i])=>{const b=document.createElement('button');b.innerHTML='<span>'+i+'</span>'+n;b.onclick=()=>pedir('/s/'+n);$('sq').appendChild(b)});
$('bl').onclick=()=>pedir('/parpadear');
$('au').onclick=()=>pedir('/auto?on='+(estado.auto?0:1));
$('vol').oninput=()=>$('vv').textContent=$('vol').value+'%';
$('vol').onchange=()=>pedir('/sonido?vol='+$('vol').value);
$('so').onclick=()=>pedir('/sonido?on='+(estado.sonido?0:1));
const pad=$('pad'),dot=$('dot');let t=0;
function mover(ev){const r=pad.getBoundingClientRect();
 const px=Math.min(Math.max(ev.clientX-r.left,0),r.width),py=Math.min(Math.max(ev.clientY-r.top,0),r.height);
 dot.style.left=px+'px';dot.style.top=py+'px';const now=Date.now();if(now-t<120)return;t=now;
 pedir('/mirar?x='+(px/r.width*2-1).toFixed(2)+'&y='+(py/r.height*2-1).toFixed(2))}
pad.addEventListener('pointerdown',e=>{pad.setPointerCapture(e.pointerId);mover(e)});
pad.addEventListener('pointermove',e=>{if(e.buttons)mover(e)});
const tx=()=>encodeURIComponent($('msg').value);
$('mo').onclick=()=>pedir('/m?t='+tx());
$('di').onclick=()=>pedir('/decir?t='+tx());
$('bo').onclick=()=>{$('msg').value='';pedir('/m?t=')};
$('bri').oninput=()=>$('bv').textContent=$('bri').value+'%';
$('bri').onchange=()=>pedir('/brillo?v='+$('bri').value);

// Ajustes
$('t1').onclick=()=>{$('ctl').style.display='';$('cfg').style.display='none';$('t1').classList.add('on');$('t2').classList.remove('on')};
$('t2').onclick=()=>{$('cfg').style.display='';$('ctl').style.display='none';$('t2').classList.add('on');$('t1').classList.remove('on');leerAjustes()};
for(let h=0;h<24;h++){$('nd').add(new Option('desde las '+h+':00',h));$('nh').add(new Option('hasta las '+h+':00',h))}
function pintarAjustes(a){if(!a||a.error){if(a)alert(a.error);return}
 $('no').checked=a.noche;$('nd').value=a.desde;$('nh').value=a.hasta;$('nom').value=a.nombre;$('url').textContent='http://'+a.nombre+'.local';
 $('alt').value=a.altitud==null?'':a.altitud;if(a.estilo!=null)$('est').value=a.estilo;
 if(a.reac){const r=a.reac;$('rc').checked=r.clima;$('rw').checked=r.wifi;$('rs').checked=r.sonido;$('tf').value=r.frio;$('ti1').value=r.ideal_desde;$('ti2').value=r.ideal_hasta;$('tc').value=r.calor;$('hs').value=r.seca;$('hh').value=r.humeda;$('ta').value=r.ajuste_temp}$('hz').textContent=a.zona_min==null?'(La hora se ajusta sola al abrir esta página.)':'';
 if(a.imu_calibrada)$('ip').textContent='Ya está calibrado. Puedes repetirlo si cambiaste cómo está montado.'}
function leerAjustes(){api('/ajustes').then(pintarAjustes)}
const guardarNoche=()=>api('/ajustes?noche='+($('no').checked?1:0)+'&desde='+$('nd').value+'&hasta='+$('nh').value).then(pintarAjustes);
$('no').onchange=guardarNoche;$('nd').onchange=guardarNoche;$('nh').onchange=guardarNoche;
$('gn').onclick=()=>{const n=$('nom').value.trim().toLowerCase();api('/ajustes?nombre='+encodeURIComponent(n)).then(a=>{pintarAjustes(a);if(!a.error)alert('Listo. Desde ahora ábrelo en http://'+n+'.local')})};
$('ga').onclick=()=>api('/ajustes?alt='+encodeURIComponent($('alt').value)).then(pintarAjustes);
$('est').onchange=()=>api('/ajustes?estilo='+$('est').value).then(pintarAjustes);
const chk=id=>'&'+id+'='+($(id).checked?1:0);
['rc','rw','rs'].forEach(id=>$(id).onchange=()=>api('/ajustes?x=1'+chk(id)).then(pintarAjustes));
$('gr').onclick=()=>api('/ajustes?'+['tf','ti1','ti2','tc','hs','hh','ta'].map(id=>id+'='+encodeURIComponent($(id).value)).join('&')).then(pintarAjustes);
$('pb').onclick=()=>api('/probar?r='+$('pr').value);
let pasoImu=0;
$('i0').onclick=()=>{const ip=$('ip'),b=$('i0');
 if(pasoImu==0){api('/imu/calibrar').then(()=>{ip.textContent='1) Míralo de frente e inclínalo hacia TU derecha (unos 30°). Sin soltarlo, pulsa:';b.textContent='Está inclinado a mi derecha';pasoImu=1})}
 else{const p=pasoImu==1?'x':'y';api('/imu/eje?paso='+p).then(d=>{if(d.error){ip.textContent=d.error;return}
  if(pasoImu==1){ip.textContent='2) Ahora inclínalo hacia adelante, hacia ti (unos 30°). Sin soltarlo, pulsa:';b.textContent='Está inclinado hacia mí';pasoImu=2}
  else{ip.textContent='¡Listo! Suéltalo: ya mira hacia el lado correcto.';b.textContent='Repetir';pasoImu=0}})}};
$('up').onclick=()=>{const f=$('bin').files[0],m=$('upm');if(!f){m.textContent='Elige el archivo .bin';return}
 m.className='';m.textContent='Enviando… no cierres esta página';
 api('/ota',{method:'POST',body:f}).then(d=>{if(d.error){m.className='err';m.textContent=d.error;return}
  m.textContent='Instalando. Robotito se reinicia; esta página se recarga en 40 s.';setTimeout(()=>location.reload(),40000)})
 .catch(()=>{m.className='err';m.textContent='Se cortó la conexión. Intenta de nuevo.'})};
$('cw').onclick=()=>{if(confirm('Robotito dejará este WiFi y creará su propia red para configurarlo. ¿Seguir?'))api('/wifi/cambiar').then(()=>alert('Conéctate a la red Robotito-… que aparece en su pantalla.'))};
$('ol').onclick=()=>{if(confirm('Todos los demás equipos (por ejemplo el Mac) tendrán que emparejarse de nuevo. ¿Seguir?'))api('/olvidar').then(d=>{if(d.token){K=d.token;localStorage.setItem('rk',K)}})};
$('rs').onclick=()=>api('/reiniciar');
const verTa=u=>api(u).then(d=>{if(d.token)$('tka').value=d.token});
$('vta').onclick=()=>verTa('/alerta/token');
$('nta').onclick=()=>{if(confirm('El token anterior dejará de funcionar en Make. ¿Seguir?'))verTa('/alerta/token?nuevo=1')};
$('pra').onclick=()=>api('/alerta',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({tipo:'warning',mensaje:'Prueba de alerta',submensaje:'Así se ve un aviso de Make en Robotito',origen:'Prueba'})});

function iniciar(){$('app').style.display='';
 api('/hora?tz='+(-new Date().getTimezoneOffset())).then(pintar).catch(()=>{});
 setInterval(()=>{if(!ocupado&&$('app').style.display!='none')pedir('/estado')},3000)}
fetch('/hola',{headers:{'X-Robotito-Token':K}}).then(r=>r.json()).then(h=>{if(h.emparejado)iniciar();else emparejar()})
 .catch(()=>$('st').textContent='Sin conexión con Robotito');
</script></body></html>)HTML";
