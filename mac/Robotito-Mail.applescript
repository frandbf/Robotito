-- Robotito-Mail.applescript — Regla de Mail: avisa a Robotito con el nombre de quien escribe.
--
-- Instalación (después de mac/instalar-inicio.sh, que deja el cliente en Application Support):
--   1. Copia este archivo a  ~/Library/Application Scripts/com.apple.mail/
--   2. Mail → Ajustes → Reglas → Añadir regla
--        Si [cualquiera] de las condiciones: "Todos los mensajes"
--        Realizar: "Ejecutar AppleScript" → Robotito-Mail
--   3. Si usas esta regla, quita la línea "Mail|email" de robotito-vigia.sh
--      para no recibir el aviso dos veces.

using terms from application "Mail"
	on perform mail action with messages losMensajes for rule laRegla
		repeat with m in losMensajes
			set quien to extract name from sender of m
			-- Con el cliente de robotito-notificaciones.py (instalado por instalar-inicio.sh): usa el
			-- Robotito y la llave guardados al emparejar, confirma que la IP es Robotito antes de
			-- mandarle la llave (#2) y la llave no queda en los argumentos, visibles con ps (#4).
			do shell script "/usr/bin/python3 -c 'import os,runpy,sys,urllib.parse as u;m=runpy.run_path(os.path.expanduser(\"~/Library/Application Support/Robotito/robotito-notificaciones.py\"));m[\"pedir\"](\"/n/email?t=\"+u.quote(sys.argv[1]),timeout=4)' " & quoted form of quien & " > /dev/null 2>&1 &"
			exit repeat -- un aviso basta, aunque lleguen varios juntos
		end repeat
	end perform mail action with messages
end using terms from
