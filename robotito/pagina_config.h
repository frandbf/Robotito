// Página de configuración (modo configuración: red propia de Robotito, http://192.168.4.1)
#pragma once

static const char PAGINA_CONFIG[] = R"HTML(<!doctype html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Configurar Robotito</title>
<style>
:root{--bg:#0f1115;--card:#1a1d24;--txt:#e8eaf0;--sub:#9aa1ad;--acc:#4fd1c5;--err:#ff9b6b}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,sans-serif;background:var(--bg);color:var(--txt);padding:18px;max-width:480px;margin:auto}
h1{font-size:22px;margin:4px 0}p{color:var(--sub);font-size:14px;line-height:1.45}
.red{display:flex;justify-content:space-between;width:100%;text-align:left;background:var(--card);color:var(--txt);border:1px solid #2a2f3a;border-radius:12px;padding:13px;margin:6px 0;font-size:15px;cursor:pointer}
.red.sel{border-color:var(--acc);box-shadow:0 0 0 1px var(--acc) inset}.red small{color:var(--sub)}
input{width:100%;padding:13px;border-radius:12px;border:1px solid #2a2f3a;background:var(--card);color:var(--txt);font-size:16px;margin:6px 0}
label{font-size:13px;color:var(--sub);display:block;margin-top:12px}
.prim{width:100%;background:var(--acc);color:#062b28;border:0;border-radius:12px;padding:14px;font-size:16px;font-weight:600;margin-top:16px;cursor:pointer}
.sec{background:none;border:0;color:var(--sub);text-decoration:underline;font-size:13px;margin-top:22px;cursor:pointer}
#msg{min-height:20px;font-size:14px;margin-top:10px}.err{color:var(--err)}
.ok{background:var(--card);border-radius:14px;padding:16px;border:1px solid var(--acc)}
</style></head><body>
<div id="paso1">
<h1>Hola, soy Robotito</h1>
<p>Elige el WiFi de tu casa u oficina. Solo funciona con redes de <b>2,4 GHz</b> (si tu router tiene dos redes, usa la que no dice "5G").</p>
<div id="lista"><p>Buscando redes…</p></div>
<button class="red" id="otra">Otra red (escribir el nombre)</button>
<div id="manual" style="display:none"><label>Nombre de la red</label><input id="ssid" autocomplete="off"></div>
<label>Clave del WiFi</label>
<input id="clave" type="password" autocomplete="off" placeholder="(vacío si la red no tiene clave)">
<label><input type="checkbox" id="ver" style="width:auto;margin:0 6px 0 0">Mostrar la clave</label>
<label>Mi nombre en la red (opcional)</label>
<input id="nombre" autocomplete="off" autocapitalize="none" placeholder="robotito-xxxx">
<button class="prim" id="guardar">Conectar</button>
<div id="msg"></div>
<button class="sec" id="fab">Volver a como salió de fábrica</button>
</div>
<div id="paso2" style="display:none" class="ok">
<h1>¡Listo!</h1>
<p>Robotito se está conectando a <b id="r2"></b>. En unos segundos mostrará un código QR en su pantalla.</p>
<p>1. Vuelve a conectar este teléfono a tu WiFi de siempre.<br>2. Escanea el QR de Robotito, o abre <b id="u2"></b></p>
<p>Si no aparece el QR y vuelve a mostrar esta red, la clave estaba mal: conéctate otra vez y repite.</p>
</div>
<script>
let elegida='';const $=id=>document.getElementById(id),msg=$('msg');
function barras(r){return r>-55?'▂▄▆█':r>-67?'▂▄▆':r>-78?'▂▄':'▂'}
fetch('/redes').then(r=>r.json()).then(d=>{
 $('nombre').placeholder=d.nombre;const l=$('lista');l.innerHTML='';
 if(!d.redes.length)l.innerHTML='<p>No encontré redes de 2,4 GHz. Usa "Otra red".</p>';
 d.redes.forEach(n=>{const b=document.createElement('button');b.className='red';
  b.innerHTML='<span></span><small>'+(n.a?'abierta ':'🔒 ')+barras(n.r)+'</small>';b.firstChild.textContent=n.s;
  b.onclick=()=>{document.querySelectorAll('.red').forEach(x=>x.classList.remove('sel'));b.classList.add('sel');elegida=n.s;$('manual').style.display='none';$('clave').focus()};
  if(n.s==d.guardada)b.click();l.appendChild(b)})}).catch(()=>$('lista').innerHTML='<p class="err">No pude leer las redes. Recarga la página.</p>');
$('otra').onclick=()=>{elegida='';document.querySelectorAll('.red').forEach(x=>x.classList.remove('sel'));$('otra').classList.add('sel');$('manual').style.display='block';$('ssid').focus()};
$('ver').onchange=()=>$('clave').type=$('ver').checked?'text':'password';
$('guardar').onclick=()=>{const s=elegida||$('ssid').value.trim(),c=$('clave').value,n=$('nombre').value.trim().toLowerCase();
 if(!s){msg.className='err';msg.textContent='Elige una red';return}
 if(c&&c.length<8){msg.className='err';msg.textContent='La clave de un WiFi tiene al menos 8 caracteres';return}
 msg.className='';msg.textContent='Guardando…';
 fetch('/wifi?ssid='+encodeURIComponent(s)+'&clave='+encodeURIComponent(c)+'&nombre='+encodeURIComponent(n)).then(r=>r.json()).then(d=>{
  if(d.error){msg.className='err';msg.textContent=d.error;return}
  $('r2').textContent=s;$('u2').textContent='http://'+d.nombre+'.local';$('paso1').style.display='none';$('paso2').style.display='block'})
 .catch(()=>{msg.className='err';msg.textContent='No pude hablar con Robotito. ¿Sigues conectado a su red?'})};
$('fab').onclick=()=>{if(confirm('Se borran el WiFi, el nombre, los equipos emparejados y los ajustes. ¿Seguro?'))fetch('/fabrica').then(()=>{msg.className='';msg.textContent='Listo. Robotito se reinicia.'})};
</script></body></html>)HTML";
