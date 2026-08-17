---
marp: true
paginate: true
footer: 'DOMjudge — tutorial de instalación y operación'
---

<!--
El tema NO se define acá: se pasa por linea de comandos.
  marp --theme-set themes/ --theme domjudge --html slides/domjudge.md
Ver los scripts de package.json (npm run dev / npm run build).
-->

<!-- _class: lead -->
<!-- _paginate: false -->
<!-- _footer: '' -->

# DOMjudge de cero a producción

## Instalación con Docker, contests, problemas, testcases y usuarios

**Tutorial práctico** · agosto 2026

---

## ¿Qué es DOMjudge?

Un **juez automático** para competencias de programación: recibe código fuente,
lo compila, lo ejecuta contra testcases y publica el veredicto.

<div class="cols">
<div>

### Resuelve

- Corrección **objetiva y reproducible**
- Ejecución **aislada** y con límites
- Scoreboard en vivo (estilo ICPC)
- Cientos de envíos sin intervención manual

</div>
<div>

### No es

- Un LMS ni un gestor de cursos
- Un editor de enunciados
- Un sistema de plagio
- Algo que se configure "solo"

</div>
</div>

> Se usa en el ICPC World Finals y en la mayoría de regionales.

---

<!-- _class: section -->

## Parte 1

# Arquitectura

*Entender las piezas antes de instalarlas*

---

<!-- _class: full -->

## Tres componentes, un solo sistema

<div class="diagram">

![Arquitectura de DOMjudge](../assets/diagrams/arquitectura.svg)

</div>

---

## ¿Qué hace cada pieza?

| Pieza | Rol | Se escala |
|---|---|---|
| **domserver** | Web (Symfony) + API REST. Entran admin, jurado y equipos. | 1 instancia |
| **MariaDB / MySQL** | Toda la persistencia: contests, problemas, envíos, veredictos. | 1 instancia |
| **judgehost** | Worker: pide trabajo, compila, ejecuta aislado, devuelve veredicto. | **N instancias** |

<div class="ok">

**Clave:** el judgehost **nunca** recibe conexiones. Él consulta la API del
domserver. Por eso puede vivir en otra máquina o red sin abrir puertos.

</div>

---

## Vocabulario mínimo

| Término | Qué es |
|---|---|
| **contest** | Ventana de tiempo con un set de problemas y sus tiempos clave. |
| **problem** | Enunciado + testcases + límites + tipo de validación. |
| **testcase** | Par `.in` / `.ans`. Es *sample* (visible) o *secret* (oculto). |
| **team** | Quien compite. Es lo que aparece en el scoreboard. |
| **user** | Cuenta de login, con roles. Se asocia a un team. |
| **language** | Lenguaje habilitado, con su script de compilación. |
| **executable** | Script empaquetado: compilador, validador o run script. |

<div class="warn">

**`team` ≠ `user`.** Un team puede tener varios users. Es el error conceptual
más común al configurar por primera vez.

</div>

---

<!-- _class: full -->

## El orden importa

<div class="diagram">

![Orden operativo de configuración](../assets/diagrams/orden-operativo.svg)

</div>

---

<!-- _class: section -->

## Parte 2

# Instalación con Docker

*De cero a un stack funcionando*

---

## Requisitos previos

- **Docker** + **Docker Compose ≥ 2.15** (por `cgroup: host`)
- ~4 GB de RAM y 10 GB de disco libres
- Puerto libre para el domserver (usaremos `12345`)
- Kernel con **cgroups** y contabilidad de memoria/swap

<div class="danger">

**El punto que más falla.** El judgehost necesita cgroups, y con cgroup v2 —el
default en Ubuntu 22.04+— además necesita `cgroup: host` en el compose: Docker
lo mete en su propio cgroup namespace y el judgehost **no arranca**, queda en
loop de reinicio quejándose de `/proc/self/cgroup`. En WSL2 hay que pasar
parámetros de kernel vía `.wslconfig`.

</div>

---

## Las tres VMs de los ramos

| VM | Ramo |
|---|---|
| `pa-vm.inf.utfsm.cl` | Programación Avanzada |
| `ed-vm.inf.utfsm.cl` | Estructuras de Datos |
| `algoco-vm.inf.utfsm.cl` | Algoritmos y Complejidad |

Cada VM es una **instancia independiente**: su propia DB, su propio domserver,
sus propios contests y sus 2 judgehosts. Un problema en una no toca a las otras.

<div class="ok">

**El mismo `docker-compose.yml` en las tres, sin cambiarle nada.** Lo único
propio de cada máquina es la contraseña del judgehost, que la genera esa
instalación y va en su `.env`.

</div>

---

<!-- _class: compact -->

## `docker-compose.yml` — DB y domserver

```yaml
services:
  mariadb:
    image: mariadb:11
    environment:
      MYSQL_ROOT_PASSWORD: rootpw     # el domserver crea el esquema con esto
      MYSQL_USER: domjudge
      MYSQL_PASSWORD: djpw
      MYSQL_DATABASE: domjudge
    command:                          # lo que pide el Config checker
      - --max-connections=1000
      - --innodb-snapshot-isolation=OFF
      - --innodb-log-file-size=512M
      - --max-allowed-packet=128M
    volumes:
      - dj-db:/var/lib/mysql          # sin esto, se pierde el contest
    healthcheck:                      # evita el error 500 del primer arranque
      test: ["CMD", "healthcheck.sh", "--connect", "--innodb_initialized"]

  domserver:
    image: domjudge/domserver:latest
    depends_on:
      mariadb: { condition: service_healthy }
    ports:
      - "12345:80"                    # único puerto publicado del stack
    environment:
      CONTAINER_TIMEZONE: America/Santiago   # o el contest corre en Amsterdam
      MYSQL_HOST: mariadb             # nombre del servicio en la red de Compose
      MYSQL_USER: domjudge
      MYSQL_PASSWORD: djpw
      MYSQL_DATABASE: domjudge
      MYSQL_ROOT_PASSWORD: rootpw
```

---

<!-- _class: compact -->

## `docker-compose.yml` — los dos judgehosts

```yaml
# ↓ va arriba del archivo, antes de services:
x-judgehost: &judgehost                 # lo que comparten, definido una vez
  image: domjudge/judgehost:latest      # MISMA versión que el domserver
  privileged: true                      # necesario para el aislamiento
  volumes:
    - /sys/fs/cgroup:/sys/fs/cgroup     # sin esto arranca pero NUNCA juzga
  cgroup: host                          # sin esto ni arranca (cgroup v2)
  environment: &judgehost-env
    DOMSERVER_BASEURL: http://domserver/
    JUDGEDAEMON_PASSWORD: ${JUDGEDAEMON_PASSWORD}   # desde .env
  depends_on: [domserver]

services:                               # el MISMO services: de la slide anterior
  judgehost-0:
    <<: *judgehost
    hostname: judgedaemon-0             # con este nombre se registra en la UI
    environment:
      <<: *judgehost-env
      DAEMON_ID: 0                      # separa workdir y cgroups en el host

  judgehost-1:
    <<: *judgehost
    hostname: judgedaemon-1             # ambos valores DEBEN ser distintos
    environment:
      <<: *judgehost-env
      DAEMON_ID: 1

volumes:
  dj-db:                                # declara el volumen que usa mariadb
```

<div class="ok">

**No hace falta copiar nada de estas slides.** El `docker-compose.yml` completo
y comentado se entrega junto con la presentación: acá se muestra sólo lo
esencial de cada parte.

</div>

---

## Dos judgehosts, una máquina

<div class="cols">
<div>

### Lo único que cambia

- `DAEMON_ID` → directorios de trabajo y cgroups separados
- `hostname` → la identidad con la que se registra en el domserver

Todo lo demás sale del bloque `&judgehost`. Un tercero son 5 líneas.

</div>
<div>

### Cuánto poner

Uno por core disponible, dejando **un core** para el domserver y la DB.

Los judgehosts no se coordinan entre sí: cada uno pide trabajo a la API por su
cuenta.

</div>
</div>

<div class="danger">

Repetir el `hostname` entre dos daemons hace que peleen por la misma fila en el
domserver y se roben trabajo. Si además hay judgehosts en otras máquinas, el
nombre tiene que ser único en **todo el cluster** (`judgedaemon-vm2-0`).

</div>

---

## Un judgehost fuera del servidor

Sirve para prestarle capacidad a otro ramo en una evaluación. En el compose de
esa máquina cambian **tres cosas**:

```yaml
  judgehost-0:
    # 1. sin depends_on: acá no hay domserver
    environment:
      # 2. URL alcanzable del domserver, con el puerto publicado
      DOMSERVER_BASEURL: http://pa-vm.inf.utfsm.cl:12345/
      # 3. el restapi.secret DE ESA instancia, no el local
    # y un hostname que no choque con los judgehosts de allá:
    hostname: judgedaemon-ed-0
```

<div class="ok">

**No hay que abrir ningún puerto en el judgehost.** La conexión siempre la
inicia él contra la API del domserver. Por eso puede vivir en otra red, detrás
de NAT, sin nada expuesto.

</div>

---

<!-- _class: compact -->

## Qué queda expuesto

| Servicio | Puerto publicado | Alcanzable desde afuera |
|---|---|---|
| **domserver** | `12345:80` | **Sí** — es la web y la API |
| **mariadb** | ninguno | No |
| **judgehost-0/1** | ninguno | No |

```yaml
networks:
  backend:            # DB + domserver. Sin gateway: ni entra ni sale tráfico.
    internal: true
  frontend:           # donde el domserver publica y los judgehosts consultan
```

<div class="ok">

La DB va **sólo** en `backend`; el domserver en las dos. Los judgehosts no
publican nada porque sólo abren conexiones de salida. Desde fuera de la VM se
llega a una sola cosa: la web.

</div>

<div class="danger">

El `docker run` de la doc oficial trae `-p 13306:3306` en la DB: eso la deja
abierta a internet con las credenciales de ejemplo. Y **UFW no lo tapa** —
Docker publica por la cadena `FORWARD`, no por `INPUT`.

</div>

---

## Levantar el stack

El orden importa: el judgehost necesita una credencial que **todavía no existe**.

```bash
docker compose up -d mariadb domserver
docker compose logs -f domserver     # esperar a que termine de migrar
```

Después de eso ya responde en `http://pa-vm.inf.utfsm.cl:12345/`

---

## La contraseña inicial de admin

No se elige: la **genera el domserver** en el primer arranque.

```bash
docker compose exec domserver \
  cat /opt/domjudge/domserver/etc/initial_admin_password.secret
```

<div class="cols">
<div>

Luego entrar a:

`http://<vm>.inf.utfsm.cl:12345`

Usuario: **`admin`**

</div>
<div>

<div class="shot-img">

![Login de DOMjudge](../assets/img/02-login.png)

</div>

</div>
</div>

---

## Credencial del judgehost

El judgehost se autentica con un usuario dedicado. Su contraseña está en el
domserver:

```bash
docker compose exec domserver \
  cat /opt/domjudge/domserver/etc/restapi.secret
```

Ese valor va al `.env`, y recién entonces arrancan los judgehosts:

```bash
echo "JUDGEDAEMON_PASSWORD=<valor>" > .env
docker compose up -d judgehost-0 judgehost-1
```

<div class="danger">

Si la credencial no coincide, las submissions quedan **en cola para siempre** y
la interfaz no lo avisa de forma evidente. Siempre revisar los logs del
judgehost al levantarlo.

</div>

---

<!-- _class: shot -->

## Interfaz de jurado (primer login)

<div class="shot-img">

![Jury interface de DOMjudge](../assets/img/03-jury-dashboard.png)

</div>

---

<!-- _class: shot -->

## Verificar que el judgehost está vivo

<div class="shot-img">

![Lista de judgehosts](../assets/img/04-judgehosts.png)

</div>

---

## Falla y no sé por qué

| Síntoma | Causa habitual |
|---|---|
| Envíos quedan en `queued` | Judgehost no conectado o credencial mala |
| Judgehost aparece rojo | Contenedor caído, o perdió la API |
| Judgehost en loop y logea `/proc/self/cgroup` | Falta `cgroup: host` en el compose |
| Horas del contest corridas | `CONTAINER_TIMEZONE` sin configurar |
| Error 500 al primer arranque | La DB aún no terminaba de migrar |

```bash
docker compose logs -f judgehost-0    # primer lugar donde mirar
```

---

<!-- _class: section -->

## Parte 3

# Configuración inicial

*Lo que hay que revisar antes de crear contenido*

---

<!-- _class: shot -->

## Lenguajes habilitados

<div class="shot-img">

![Lenguajes habilitados y deshabilitados](../assets/img/05-languages.png)

</div>

<div class="note">

Habilitar sólo los lenguajes que se van a permitir. Cada lenguaje tiene su
`executable` de compilación asociado.

</div>

---

<!-- _class: shot -->

## Configuración general

<div class="shot-img">

![Configuration, pestaña Scoring](../assets/img/06-config-general.png)

</div>

<div class="note">

`Penalty time` y `Verification required` son las dos que más cambian el
comportamiento del contest.

</div>

---

<!-- _class: shot -->

## Configuración — qué ven los equipos

<div class="shot-img">

![Opción Allow team submission download en la pestaña Display](../assets/img/06b-config-display.png)

</div>

<div class="ok">

Pestaña **Display**. Para que los alumnos puedan **recuperar el código que
enviaron** en una evaluación pasada, esta opción tiene que estar en `Yes`. En
`No` (el default) no tienen forma de bajarlo.

</div>

---

<!-- _class: section -->

## Parte 4

# Crear un contest

*La ventana de tiempo donde todo ocurre*

---

<!-- _class: full -->

## Los cinco tiempos de un contest

<div class="diagram">

![Momentos clave de un contest](../assets/diagrams/timeline-contest.svg)

</div>

---

## Qué significa cada tiempo

| Tiempo | Efecto |
|---|---|
| **activate** | El contest se vuelve visible. Todavía no se puede enviar. |
| **start** | Se abren los envíos. El reloj de la competencia arranca. |
| **freeze** | El scoreboard se congela. Los equipos siguen enviando. |
| **end** | Se cierran los envíos. |
| **unfreeze** | Se revelan los resultados finales. |

<div class="warn">

`freeze` y `unfreeze` son **opcionales**. Si no los usas, el scoreboard queda
en vivo todo el tiempo.

</div>

---

<!-- _class: shot -->

## La lista de contests

<div class="shot-img">

![Lista de contests con el Demo contest](../assets/img/07-contests-list.png)

</div>

<div class="note">

`Add new contest` para crearlo a mano, o `Import contest` desde un YAML. La
instalación viene con el **Demo contest** de ejemplo.

</div>

---

<!-- _class: shot -->

## Formulario del contest — datos generales

<div class="shot-img">

![Formulario Add contest](../assets/img/07b-contest-general.png)

</div>

---

<!-- _class: shot -->

## Formulario del contest — tiempos

<div class="shot-img">

![Tiempos del contest en el formulario](../assets/img/08-contest-times.png)

</div>

<div class="note">

`End time` acepta tiempo relativo: `+04:00:00` son cuatro horas después del
start. Los tiempos vacíos (freeze, unfreeze) simplemente no se aplican.

</div>

---

<!-- _class: shot -->

## Formulario del contest — visibilidad

<div class="shot-img">

![Opción Enable public scoreboard en el formulario del contest](../assets/img/07c-contest-public.png)

</div>

<div class="danger">

**Un contest de prueba se filtra por acá.** Con `Enable public scoreboard` en
`Yes` cualquiera lo ve sin loguearse: sirve para el contest real, pero si estás
armando uno de prueba antes de la evaluación hay que dejarlo en `No`, o los
alumnos ven los problemas antes de tiempo.

</div>

<div class="note">

`Open contest to all teams` evita tener que listar equipo por equipo.

</div>

---

<!-- _class: shot -->

## El contest creado

<div class="shot-img">

![Detalle del contest TESTING, activo](../assets/img/08b-contest-detail.png)

</div>

<div class="note">

`This contest is currently active`. Desde acá se puede **`start now`** o
**`delay start`** sin editar el formulario de nuevo.

</div>

---

<!-- _class: section -->

## Parte 5

# Problemas y testcases

*El corazón del asunto*

---

## Testcases: sample vs secret

<div class="cols">
<div>

### sample

- **Visibles** para el equipo
- Salen en el enunciado
- Sirven para verificar formato de I/O
- Van en `data/sample/`

</div>
<div>

### secret

- **Ocultos**
- Son los que realmente evalúan
- Deben cubrir bordes: mínimos, máximos, degenerados
- Van en `data/secret/`

</div>
</div>

<div class="warn">

El orden de ejecución importa: DOMjudge corre los testcases en orden y se
detiene en el primer fallo. Poner casos rápidos y discriminantes primero.

</div>

---

<!-- _class: shot -->

## Crear el problema desde la UI

<div class="shot-img">

![Formulario Add problem](../assets/img/09-problem-new.png)

</div>

<div class="note">

Es el camino recomendado para el primer problema: se ve qué campos existen y qué
significa cada uno antes de esconderlos en un archivo de metadata.

</div>

---

<!-- _class: shot -->

## Cargar o editar testcases desde la UI

<div class="shot-img">

![Pantalla de testcases del problema](../assets/img/11-testcases.png)

</div>

---

<!-- _class: shot -->

## El problema ya cargado

<div class="shot-img">

![Detalle del problema, con el botón Export](../assets/img/10-problem-detail.png)

</div>

---

## Cuando son muchos problemas

Hacerlo por la UI es claro pero **no escala**: cada testcase es una subida
manual, y no queda nada versionable.

<div class="cols">
<div>

### Exportar

Un problema ya armado se **exporta a zip** desde `Problems`. Ese zip es el
problem package completo.

</div>
<div>

### Importar

Ese mismo zip se importa en otro contest, en otro semestre o en **otra de las
tres VMs**, en un paso.

</div>
</div>

<div class="ok">

Flujo práctico: armar el primero por la UI, exportarlo, y de ahí en adelante
trabajar sobre el zip — que además se puede tener en un repositorio git.

</div>

---

## Anatomía de un problem package

```text
suma/
├── domjudge-problem.ini      # metadata propia de DOMjudge
├── problem.yaml              # metadata del formato estándar
├── problem_statement/
│   └── problem.pdf           # el enunciado que ve el equipo
├── data/
│   ├── sample/               # testcases VISIBLES
│   │   ├── 1.in
│   │   └── 1.ans
│   └── secret/               # testcases OCULTOS
│       ├── 1.in
│       ├── 1.ans
│       ├── 2.in
│       └── 2.ans
└── submissions/
    ├── accepted/solucion.cpp     # debe dar AC
    └── wrong_answer/mala.cpp     # debe dar WA
```

Se sube comprimido: `zip -r suma.zip .`

---

## Los archivos de metadata

<div class="cols">
<div>

#### `domjudge-problem.ini`

```ini
probid    = suma
timelimit = 2
color     = #FF6600
```

</div>
<div>

#### `problem.yaml`

```yaml
name: Suma de dos números
validation: default
limits:
  memory: 512
```

</div>
</div>

<div class="ok">

`submissions/accepted/` no es decorativo: DOMjudge **ejecuta** esas soluciones
al importar y avisa si el veredicto no es el esperado. Es tu test de que los
testcases están bien.

</div>

---

<!-- _class: shot -->

## Importar el problema (zip)

<div class="shot-img">

![Lista de problemas del contest](../assets/img/09-problems-list.png)

</div>

---

## Validación: ¿cómo se compara la salida?

| Tipo | Cuándo usarlo |
|---|---|
| **default** | Salida única y exacta (con tolerancia de espacios). |
| **default + flags** | Comparación de floats: `float_tolerance 1e-6`. |
| **custom / special** | Múltiples respuestas válidas, salida interactiva. |

<div class="note">

El validador custom es un `executable` que recibe entrada, salida esperada y
salida del equipo, y decide con su código de retorno. Es el 10% de los casos,
pero cuando se necesita no hay alternativa.

</div>

---

<!-- _class: section -->

## Parte 6

# Usuarios y contraseñas

*Team ≠ user*

---

## Roles disponibles

| Rol | Puede |
|---|---|
| **team** | Enviar soluciones, hacer preguntas (clarifications). |
| **jury** | Ver todos los envíos, rejudgear, responder preguntas. |
| **admin** | Todo lo anterior + configuración del sistema. |
| **balloon** | Ver la cola de globos por problema resuelto. |

<div class="warn">

Un user con rol `team` **debe** tener un team asociado, o no podrá enviar nada.

</div>

---

<!-- _class: shot -->

## Las categorías de teams

<div class="shot-img">

![Lista de categorías de teams](../assets/img/11c-categories.png)

</div>

<div class="warn">

El `group_ids` de un import tiene que ser el **ID de una categoría que ya
exista**. Si el listado trae la sigla del ramo, hay que crear esa categoría
primero.

</div>

---

## Qué se configura en una categoría

<div class="cols">
<div>

### Color

Cada categoría puede tener un **color**, y el scoreboard pinta con él las filas
de sus teams. Sirve para distinguir de un vistazo dos secciones, o a los
paralelos de otra sede.

</div>
<div>

### Visible

Una categoría se puede **ocultar** (`visible: no`): sus teams siguen compitiendo
y enviando, pero **no aparecen en el scoreboard**.

</div>
</div>

<div class="ok">

Ocultar es lo que se usa para las cuentas del equipo docente: probás los
problemas con una cuenta real, sin ensuciar el ranking de los alumnos. Es
exactamente para qué existen las categorías `System` y `Organisation` que vienen
por defecto.

</div>

---

<!-- _class: shot -->

## La lista de teams

<div class="shot-img">

![Lista de teams](../assets/img/11b-teams-list.png)

</div>

<div class="note">

`Add new team` para uno a uno, `Import teams` para el archivo generado.

</div>

---

<!-- _class: shot -->

## Crear un team

<div class="shot-img">

![Formulario Add team](../assets/img/12-team-new.png)

</div>

---

<!-- _class: shot -->

## Crear un usuario y asignarle roles

<div class="shot-img">

![Formulario Add user](../assets/img/13-user-new.png)

</div>

---

<!-- _class: shot -->

## Los roles del usuario

<div class="shot-img">

![Roles del usuario, con Team Member marcado](../assets/img/13b-user-roles.png)

</div>

<div class="note">

Un alumno lleva **sólo** `Team Member`. Necesita al menos un rol: sin ninguno,
el formulario no guarda.

</div>

---

## Generar contraseñas en masa

`Manage team passwords` en el menú de administrador: genera contraseñas para
varios usuarios de una vez y deja un archivo para repartir.

<div class="danger">

Las contraseñas generadas se muestran **una sola vez**. Descargar y guardar el
archivo antes de cerrar la pantalla.

</div>

---

## Cargar muchos equipos de una vez

Para un curso entero, crear a mano no escala. `Import / export` acepta **JSON**
con los teams y las cuentas.

| Archivo | Qué crea | Campo clave |
|---|---|---|
| `teams.json` | Los teams del scoreboard | `group_ids` → la categoría |
| `accounts.json` | Las cuentas de login | `team_id` → a qué team entra |

<div class="warn">

**Orden:** primero `teams.json`, después `accounts.json`. Las cuentas apuntan a
los teams, así que si van al revés el import falla.

</div>

---

<!-- _class: compact -->

## El formato de los dos archivos

<div class="cols">
<div>

#### `teams.json`

```json
[
  {
    "id": "202373026",
    "icpc_id": "",
    "group_ids": ["INF221"],
    "name": "[CC] JUAN PEREZ SOTO",
    "members": "202373026",
    "organization_id": "UTFSM"
  }
]
```

</div>
<div>

#### `accounts.json`

```json
[
  {
    "id": "202373026",
    "username": "202373026",
    "type": "team",
    "team_id": "202373026",
    "name": "JUAN PEREZ SOTO"
  }
]
```

</div>
</div>

El **rol** hace de `id`, de `username` y de `team_id`: un alumno, un team.
`group_ids` es la sigla del ramo y tiene que existir como categoría.

---

## La app para generarlos

Pegar el listado del ramo y descargar los dos archivos, sin tocar la terminal.

<div class="cols">
<div>

### Entra

- Sigla del ramo y **sede** (`CC` / `SJ`)
- El separador del listado
- `NOMBRE COMPLETO` + separador + `ROL`

</div>
<div>

### Sale

- `teams.json` y `accounts.json`
- Tabla editable antes de exportar: corregir, agregar o eliminar alumnos

</div>
</div>

<div class="ok">

Avisa de lo que rompe el import: **roles duplicados**, filas sin nombre o sin
rol, y sigla faltante. Con eso pendiente, no deja descargar.

</div>

---

<!-- _class: section -->

## Parte 7

# La prueba de fuego

*Un envío real, de punta a punta*

---

## Los veredictos

| Veredicto | Significa |
|---|---|
| `CORRECT` | Todos los testcases pasaron |
| `WRONG-ANSWER` | La salida no coincide con la esperada |
| `TIMELIMIT` | Excedió el límite de tiempo |
| `RUN-ERROR` | Crash, exit code distinto de 0, memoria excedida |
| `COMPILER-ERROR` | No compiló |
| `NO-OUTPUT` | El programa no escribió nada |

<div class="note">

DOMjudge se detiene en el primer testcase que falla: el veredicto refleja ese
caso, no un puntaje parcial.

</div>

---

<!-- _class: shot -->

## Scoreboard

<div class="shot-img">

![Scoreboard público del Demo contest](../assets/img/19-scoreboard.png)

</div>

---

## Checklist antes de abrir un contest real

<ul class="steps">
<li>El judgehost aparece activo y con "last seen" fresco</li>
<li>Los lenguajes que usarán los equipos están habilitados</li>
<li>Cada problema importó sus <code>submissions/accepted</code> con AC</li>
<li>Enviaste una solución de prueba y llegó a veredicto</li>
<li>Los tiempos del contest están en la zona horaria correcta</li>
<li>Todos los users tienen team y contraseña entregada</li>
<li>Probaste el login con una cuenta de equipo real</li>
</ul>

---

<!-- _class: lead -->
<!-- _footer: '' -->

# Recursos

- **`docker-compose.yml` completo y comentado** — se entrega con esta charla
- Manual oficial — **domjudge.org/docs/manual**
- Repositorio — **github.com/DOMjudge/domjudge**
- Imágenes Docker — **hub.docker.com/u/domjudge**
- Formato de problemas — **kattis.com/problem-package-format**

**¿Preguntas?**
