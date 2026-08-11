# gen-users

Página web para generar los `teams.json` y `accounts.json` que DOMjudge importa,
sin tocar la línea de comandos. Reemplaza a los scripts `user2team.py` /
`user2accounts.py`: produce **exactamente el mismo archivo**, verificado byte a
byte contra ellos.

## Uso

Abrir `index.html` en el navegador (doble clic; no necesita servidor ni internet).

1. **Sigla del ramo** — va en `group_ids`. Ej. `INF221`.
2. **Sede** — `CC` (Casa Central) o `SJ` (San Joaquín). Se usa como prefijo del
   nombre del team: `[CC] NOMBRE APELLIDO`.
3. **Separador** — tabulación, coma, punto y coma, o detectarlo solo.
4. **Listado** — pegar una línea por alumno: `NOMBRE COMPLETO` + separador + `ROL`.
5. Revisar la tabla: cada nombre y rol se puede **editar**, las filas se pueden
   **eliminar** con la ✕, y se pueden **agregar** alumnos que no estaban.
6. Descargar los dos archivos.

Lo que se exporta es la tabla, no el texto pegado. Editar el listado o cambiar el
separador la rehace desde cero (hay un botón para forzarlo).

Tolerancias del parseo:

- Si la línea no trae el separador elegido (típico al copiar desde un PDF), se
  acepta el rol numérico al final.
- Con más de dos columnas, la primera es el nombre y el rol es el primer campo
  numérico que venga después. Esas filas se avisan para revisarlas.
- Las líneas que no calzan se listan como omitidas, en vez de desaparecer en
  silencio.
- Avisa de **roles duplicados** y de filas incompletas, que hacen fallar el
  import completo en DOMjudge, y bloquea la descarga hasta arreglarlos.

## Importar en DOMjudge

`Import / export` en la interfaz de jurado, en este orden:

1. `teams.json` — las cuentas apuntan a los teams, así que van primero.
2. `accounts.json`

La categoría cuyo ID es la sigla (`Team Categories`) y la afiliación `UTFSM`
(`Team Affiliations`) tienen que existir antes, o el import falla.
