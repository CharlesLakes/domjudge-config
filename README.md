# Tutorial DOMjudge

Tutorial práctico de [DOMjudge](https://www.domjudge.org/) para levantar y
operar un juez automático: desde el despliegue con Docker hasta correr una
evaluación real con problemas, testcases, equipos y contraseñas.

El repo tiene las dos mitades del tutorial:

| Directorio | Qué es |
|---|---|
| `stack/` | El despliegue real: `docker-compose.yml` con MariaDB + domserver + 2 judgehosts, y los `executables` propios. Es el que corre en las VMs de los ramos. |
| `slides/` | La presentación Marp que explica ese stack paso a paso, con screenshots de cada pantalla de la UI. |
| `gen-users/` | App de una sola página para generar `teams.json` y `accounts.json` desde el listado de un ramo. |
| `assets/`, `diagrams/`, `themes/` | Screenshots, diagramas (Mermaid → SVG) y el tema Marp. |

**Audiencia:** profesores, ayudantes u organizadores de competencias con manejo
básico de terminal y Docker. No se asume experiencia previa con jueces
automáticos.

## El vocabulario primero

Casi toda la confusión inicial viene de acá, así que vale fijarlo antes de tocar
nada:

| Concepto | Qué es |
|---|---|
| **domserver** | Aplicación web (Symfony) + API + base de datos MariaDB/MySQL. Es donde entran jurado, equipos y admin. |
| **judgehost** | Worker que toma submissions de la cola y las compila/ejecuta en un entorno aislado. Se escala horizontalmente (N judgehosts). |
| **contest** | Ventana de tiempo con un conjunto de problemas. Tiene tiempos de *activate*, *start*, *freeze*, *end* y *unfreeze*. |
| **problem** | Enunciado + testcases + límites (tiempo/memoria) + configuración de validación. |
| **testcase** | Par de archivos `.in` / `.ans`. Pueden ser *sample* (visibles al equipo) o *secret*. |
| **team** | Entidad que compite y aparece en el scoreboard. |
| **user** | Cuenta de login. Se asocia a un team y a uno o más roles (`admin`, `jury`, `team`, `balloon`). Team ≠ user. |
| **language** | Lenguaje habilitado, con su script de compilación. |
| **executable** | Script empaquetado (compilador, validador, run script) que ejecuta el judgehost. |

## Requisitos del host

- Docker + **Docker Compose ≥ 2.15** (antes no existe la propiedad `cgroup:`).
- ~4 GB de RAM y 10 GB de disco libres.
- **cgroup v2** (el default desde Ubuntu 22.04) y kernel **≥ 5.19**, que es lo
  que DOMjudge necesita para reportar el peak de memoria.

El punto que más falla son los cgroups del judgehost. Con cgroup v2 hacen falta
tres cosas, y las tres ya están en `stack/docker-compose.yml`: `privileged:
true`, el bind mount de `/sys/fs/cgroup` y **`cgroup: host`**. Sin la última,
Docker aísla el contenedor en su propio cgroup namespace y el judgehost ni
arranca: queda en loop de reinicio con `missing cgroup hierarchy prefix under
/proc/self/cgroup`.

Los parámetros de kernel `cgroup_enable=memory swapaccount=1` que aparecen en
mucha documentación (y en el propio mensaje de error del judgehost) son de la
era cgroup v1; en un kernel sin `CONFIG_MEMCG_V1` no hacen nada. No hay que
tocar GRUB para esto. En WSL2 el equivalente se pasa por `.wslconfig`.

## Levantar el stack de cero

El orden importa: el judgehost necesita una credencial que **todavía no
existe** cuando arranca el domserver por primera vez.

```bash
cd stack

# 1. DB y domserver. Esperar a que termine de migrar antes de seguir.
docker compose up -d mariadb domserver
docker compose logs -f domserver

# 2. La contraseña de admin no se elige: la genera el domserver.
docker compose exec domserver \
  cat /opt/domjudge/domserver/etc/initial_admin_password.secret

# 3. La credencial del judgehost sale de otro archivo, y va al .env.
docker compose exec domserver \
  cat /opt/domjudge/domserver/etc/restapi.secret
echo "JUDGEDAEMON_PASSWORD=<ese valor>" > .env

# 4. Recién ahora los judgehosts.
docker compose up -d judgehost-0 judgehost-1
```

El domserver queda en `http://<vm>/` con usuario `admin` (el puerto sale del
`ports:` del compose). Antes de dar el stack por bueno: en `Judgehosts` los dos
tienen que aparecer activos y con *last seen* fresco.

## Después de instalar

En orden, que es el que evita rehacer trabajo:

1. **Lenguajes** — habilitar sólo los que se van a permitir.
2. **Timezone** — `CONTAINER_TIMEZONE` ya viene en el compose; si no se
   configura, los tiempos del contest se ven corridos.
3. **Contest** — shortname, los cinco tiempos, y `Enable public scoreboard` en
   `No` si es un contest de prueba (si no, los alumnos ven los problemas antes).
4. **Problemas** — el primero por la UI para ver qué campos existen; después
   exportarlo a zip y trabajar sobre el problem package, que sí es versionable.
5. **Categorías, teams y users** — las categorías van primero, porque el
   `group_ids` del import tiene que apuntar a una que ya exista. Después
   `teams.json` y recién entonces `accounts.json`.
6. **Contraseñas** — `Manage team passwords` las genera en masa y las muestra
   **una sola vez**: descargar el archivo antes de cerrar la pantalla.
7. **La prueba de fuego** — un envío real que llegue a veredicto.

## Errores frecuentes

| Síntoma | Causa habitual |
|---|---|
| Judgehost en loop, logea `/proc/self/cgroup` | Falta `cgroup: host` en el compose |
| Envíos quedan en `queued` para siempre | `JUDGEDAEMON_PASSWORD` no coincide con `restapi.secret`. La UI no lo grita: está en los logs del judgehost |
| Judgehost aparece rojo | Contenedor caído, o perdió la API |
| Horas del contest corridas | `CONTAINER_TIMEZONE` sin configurar |
| Error 500 al primer arranque | La DB aún no terminaba de migrar |

```bash
docker compose logs -f judgehost-0    # primer lugar donde mirar
```

## Despliegue real: tres VMs

Una instalación independiente por ramo, cada una con 2 judgehosts en la misma
máquina:

| VM | Ramo |
|---|---|
| `pa-vm.inf.utfsm.cl` | Programación Avanzada |
| `ed-vm.inf.utfsm.cl` | Estructuras de Datos |
| `algoco-vm.inf.utfsm.cl` | Algoritmos y Complejidad |

`stack/docker-compose.yml` es el mismo archivo para las tres, sin cambios. Lo
único propio de cada máquina es `JUDGEDAEMON_PASSWORD` en `stack/.env`, que se
genera por instalación. No comparten DB ni contests.

Ese mismo archivo es el que se levanta en la demo en vivo de la charla: no hay
una versión "de juguete" y otra "de verdad". Todo lo que se muestra en las
slides es directamente aplicable.

Dos cosas que el compose deja anotadas y conviene no descubrir a mano: la DB no
publica puertos (para un cliente externo, `127.0.0.1:13306:3306` + túnel SSH,
nunca `13306:3306` a secas, que publica en `0.0.0.0` y **UFW no lo bloquea**
porque Docker publica por la cadena `FORWARD`), y si el judgehost vive en otra
VM hay que cambiar `DOMSERVER_BASEURL` por una URL alcanzable y usar el
`restapi.secret` de *esa* instancia.

## La presentación

Requiere Node.js ≥ 20. Los scripts están en `package.json`:

```bash
npm install
npm run diagrams     # diagrams/*.mmd → assets/diagrams/*.svg (hace falta una vez)
npm run dev          # preview con recarga en vivo
npm run build        # dist/domjudge.html + dist/domjudge.pdf
```

El deck son 7 partes: arquitectura, instalación con Docker, configuración
inicial, crear un contest, problemas y testcases, usuarios y contraseñas, y la
prueba de fuego.

Convenciones, por si se edita:

- **Español** en todo el contenido; se mantienen en inglés los términos propios
  de DOMjudge (`contest`, `judgehost`, `testcase`, `submission`, veredictos).
- Una idea por slide. Bloques de código de máximo ~12 líneas; si es más largo,
  vive en `stack/` y la slide muestra solo lo esencial.
- Todo comando que aparezca en una slide debe haber sido ejecutado y verificado
  contra el stack de `stack/` antes de quedar fijo.
- Separador de slides: `---` en una línea sola. Notas del presentador:
  comentarios HTML (`<!-- nota -->`).

## Pendientes

- [ ] Fijar la versión de DOMjudge: el compose usa `:latest` en domserver y
      judgehost, y las dos **deben** coincidir. Anotarla acá y en los
      screenshots.
- [ ] Unificar el puerto: el compose publica `80:80`, pero las slides y un
      comentario del compose todavía dicen `:12345`.
- [ ] Un problema de ejemplo empaquetado en el repo (`stack/problems/suma/`),
      para no depender de armarlo en vivo.
- [ ] Comando de consola para resetear la contraseña de un usuario.

## Recursos

- Documentación oficial: https://www.domjudge.org/docs/manual/
- Repositorio: https://github.com/DOMjudge/domjudge
- `domjudge-packaging`, fuente de las imágenes oficiales y la referencia buena
  para los `docker run` (el README de Docker Hub está desactualizado):
  https://github.com/DOMjudge/domjudge-packaging
- Formato de problem package (Kattis / problemtools):
  https://www.kattis.com/problem-package-format/
- Marp: https://marp.app/
