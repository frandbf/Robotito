-- Robotito-Mail.applescript — Regla de Mail: avisa a Robotito con el nombre de quien escribe.
--
-- Instalación:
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
			-- Usa el Robotito y la llave guardados al emparejar (robotito-notificaciones.py emparejar)
			set leer to "/usr/bin/python3 -c 'import json,os,sys;c=json.load(open(os.path.expanduser(\"~/Library/Application Support/Robotito/config.json\")));print(c.get(sys.argv[1],\"\"))' "
			set llave to do shell script leer & "token"
			set robot to do shell script leer & "host"
			do shell script "curl -s -m 4 -H " & quoted form of ("X-Robotito-Token: " & llave) & " -G --data-urlencode " & quoted form of ("t=" & quien) & " " & quoted form of ("http://" & robot & "/n/email") & " > /dev/null 2>&1 &"
			exit repeat -- un aviso basta, aunque lleguen varios juntos
		end repeat
	end perform mail action with messages
end using terms from
