/* Generado por herramientas/frases.py a partir de original/rivals.js. No editar a mano. */

#define NRIVALES 3
#define NEVENTOS 31
#define MAXFRASES 4
enum { EV_HELLO, EV_THINK, EV_WIN, EV_BIGWIN, EV_CUT, EV_LOSE, EV_BIGLOSE, EV_TRUMPED, EV_ZERO, EV_TWENTY, EV_FORTY, EV_YOUSING, EV_SWAP, EV_ARRASTRE, EV_LAST, EV_LASTLOST, EV_VUELTAS, EV_ENDWIN, EV_ENDLOSE, EV_HURRY, EV_BUENAS, EV_PLAYERBUENAS, EV_STREAK, EV_MATEHELLO, EV_MATEWIN, EV_MATELOAD, EV_MATEOOPS, EV_MATELOSE, EV_MATESING, EV_MATEVICTORY, EV_MATEDEFEAT };
static const char *EV_NOMBRE[NEVENTOS] = { "hello", "think", "win", "bigWin", "cut", "lose", "bigLose", "trumped", "zero", "twenty", "forty", "youSing", "swap", "arrastre", "last", "lastLost", "vueltas", "endWin", "endLose", "hurry", "buenas", "playerBuenas", "streak", "mateHello", "mateWin", "mateLoad", "mateOops", "mateLose", "mateSing", "mateVictory", "mateDefeat" };
static const char *RIVAL_ID[NRIVALES] = { "julian", "vera", "dario" };
static const char *RIVAL_NOMBRE[NRIVALES] = { "Julián", "Vera", "Darío" };
static const char *RIVAL_INICIAL[NRIVALES] = { "J", "V", "D" };
static const char *FRASES[NRIVALES][NEVENTOS][MAXFRASES] = {
  { /* julian */
    { "A ver qué nos trae la baraja. Yo ya jugaba a esto cuando tú no habías nacido.", "Siéntate, que hoy paga los cafés el que pierda.", "Llevo cuarenta años en este bar. La silla ya tiene mi forma.", "Tú baraja, chaval, que yo ya me sé el final." }, /* hello */
    { "Un momento, que eche cuentas. Con los dedos, como antes.", "Esta tiene más miga que el pan del pueblo.", "Mmm. Déjame que me ponga las gafas de cerca.", "No me metas prisa, que a mi edad todo va al ralentí." }, /* think */
    { "Baza al bolsillo, y sin despeinarme.", "Para casa. Poquito a poco se llena el cántaro.", "Esta, a la saca del abuelo.", "Lento, pero seguro. Como yo." }, /* win */
    { "¡Ay, qué bonito! Estos tantos me los apunto con letra grande.", "¡Toma ya! Esto es como cobrar la pensión dos veces.", "¡Madre mía! Con esto me invito a churros toda la semana.", "¡Ja! Esto no lo hacía ni mi cuñado, y era un hacha." }, /* bigWin */
    { "¡Fallo con triunfo! Lo siento, majo, en el guiñote no hay amigos.", "Triunfazo al canto. Eso te pasa por sacar el as a pasear.", "¡Zas! A esto en mis tiempos lo llamábamos educación.", "Te fallo, chaval. No es nada personal, es tradición." }, /* cut */
    { "Bien tirada, sí señor.", "Esa me la has leído. ¿Me miras las cartas en el reflejo de las gafas?", "Vale, vale. Disfrútala, que no se repite.", "Hoy me han puesto el café sin azúcar, y se nota." }, /* lose */
    { "¡Mi as! Me lo quitas como quien le quita un caramelo a un niño.", "Uy, uy, uy. Esa baza me ha dolido más que la rodilla en invierno.", "¡Ay, mi madre! Que me sube la tensión.", "Eso no se le hace a un jubilado. Voy a llamar a mi nieto." }, /* bigLose */
    { "¿Me fallas? A tu edad yo tenía más respeto por los mayores.", "Con triunfo, claro. Así cualquiera.", "Muy bonito. Fallarle a un abuelo. Tu madre estaría orgullosa.", "¡Ay! Me has dado donde más duele: en el orgullo." }, /* trumped */
    { "Una baza de pobres. Ni para un café da.", "Dos cartas y ni un tanto. Qué miseria.", "Esta baza vale lo mismo que la subida de la pensión: nada.", "Cero. Como mi paciencia con el árbitro del domingo." }, /* zero */
    { "¡Veinte en {palo}! Todavía me acuerdo de cómo va esto.", "¡Canto veinte en {palo}! El rey y la sota, juntitos como en el baile del pueblo.", "¡Veinte en {palo}! Y sin chuleta, que conste.", "¡Veinte en {palo}, chaval! Apúntalas tú, que a mí me tiembla el pulso." }, /* twenty */
    { "¡Las cuarenta! Hoy me sonríe la baraja.", "¡Las cuarenta! Las tenía guardadas como el jamón para Navidad.", "¡Las cuarenta! ¡Que se entere todo el bar!", "¡Las cuarenta! Esto no me pasaba desde el ochenta y dos." }, /* forty */
    { "¿Cantas? Pues canta, canta, que luego lloras.", "Vaya, vaya. El chaval sabe solfeo.", "Veinte, cuarenta... Yo cantaba en el coro, y mejor.", "Canta lo que quieras. El que ríe el último, ríe mejor." }, /* youSing */
    { "Cambio el siete. Lo que es mío, es mío.", "El siete por el triunfo. Esto es de manual, chaval.", "Siete fuera, triunfo dentro. Truco viejo, pero funciona.", "Hago el cambio. ¿Qué te creías, que no me había dado cuenta?" }, /* swap */
    { "Se acabó el mazo. Ahora a arrastrar, y aquí se ve quién sabe contar.", "Arrastre. Ya no hay sorpresas: asistir, montar o fallar.", "Ahora, cartas vistas. Aquí es donde los abuelos repartimos leña.", "Sin mazo. Ahora te cuento las cartas como cuento las pastillas." }, /* arrastre */
    { "¡Las diez de últimas! El postre, siempre para el abuelo.", "Y las de últimas, para mí. Como debe ser.", "¡Diez de últimas! El chupito de la casa.", "La última baza y las diez. El que sabe, sabe." }, /* last */
    { "Las de últimas para ti. Disfrútalas, que no se repite.", "Hasta las diez de últimas me quitas. Qué juventud.", "Llévatelas, que a mí ya no me caben más disgustos.", "Diez de últimas para ti. Esto lo hablamos luego en el bar." }, /* lastLost */
    { "Nadie llega a ciento uno. ¡Nos vamos de vueltas, que esto no se queda así!", "Ni buenas ni nada. Otra mano, y los puntos se quedan.", "¡De vueltas! Pide otro café, que esto va para largo.", "Otra mano. A mi edad, todo lo bueno se repite." }, /* vueltas */
    { "Partida para el abuelo. Pide otra ronda, que paga el que pierde.", "Gané. Ya te lo dije: la experiencia es un grado.", "Ganada. Esta noche duermo como un bebé.", "¡Partida! Voy a contárselo al de la tienda." }, /* endWin */
    { "Me has ganado. Pero no se lo cuentes a los del bar.", "Buena partida. Las cartas piden revancha.", "Me ganas porque hoy no llevo las gafas buenas.", "Bien jugado, chaval. Mañana, revancha a primera hora." }, /* endLose */
    { "¿Te has dormido? A mi edad no se puede esperar tanto.", "Tira, hombre, que se me enfría el café.", "Venga, que me está creciendo la barba.", "¿Estás pensando o estás rezando?" }, /* hurry */
    { "¡Ya estoy en buenas! Ahora empieza lo serio.", "En buenas. El abuelo ya huele la victoria.", "¡Buenas! Ve sacando la cartera, chaval.", NULL }, /* buenas */
    { "¿Ya en buenas? No te emociones, que esto es largo.", "En buenas, ¿eh? Yo también lo estuve, en el setenta y nueve.", "Buenas tú. Pero el que llega a ciento uno es el que gana.", NULL }, /* playerBuenas */
    { "¿Otra? Me estás dejando como un colador.", "Tres seguidas. Voy a cambiar de silla, a ver si es eso.", "Esto es un atraco a mano armada.", NULL }, /* streak */
    { "Hoy vamos juntos, pareja. Tú carga, que ya mato yo.", "Pareja, tranquilidad. Que entre los dos sumamos muchas tardes de bar.", "Tú enfrente y yo aquí, como mandan los cánones. ¡A por ellos!", NULL }, /* mateHello */
    { "¡Eso es, pareja! ¡A la saca!", "¡Toma ya! Entre los dos no hay quien nos tosa.", "¡Qué baza, pareja! Esta la enmarco y la cuelgo en el bar.", "¡Para nosotros! Hoy los churros los pagan ellos." }, /* mateWin */
    { "¡Bien cargada, pareja! Así da gusto.", "¡Eso, eso! Tú echa, que aquí hay sitio.", "¡Qué generosidad, pareja! Ni mi cuñado en Navidad.", "¡Buena carga! Se nota que sabes de esto." }, /* mateLoad */
    { "¡Pero pareja, que esa ya era mía!", "¡Que íbamos juntos, pareja! ¿Te presto las gafas?", "Me has matado a mí. A mí, que te invité al café.", NULL }, /* mateOops */
    { "Nada, pareja, esa se nos ha escapado.", "Ay, pareja, que nos roban la cartera.", "Tranquilidad, pareja. Peor fue la mili.", "Esa ha dolido, pareja. Pásame las pastillas de la tensión." }, /* mateLose */
    { "¡Olé esa voz, pareja! ¡Que tiemblen!", "¡Así se canta, pareja! Ni en la rondalla.", "¡Qué cante, pareja! Se me ha puesto la piel de gallina.", NULL }, /* mateSing */
    { "¡Ganamos, pareja! ¡Que saquen el vino bueno!", "¡Vaya par de fenómenos! Mañana, a la misma hora.", "¡Partida nuestra! Esto lo cuento yo en el bar un mes entero.", NULL }, /* mateVictory */
    { "Hemos perdido, pareja. La culpa, de la baraja, por supuesto.", "Otra vez será, pareja. Los cafés, a medias.", "Nos han ganado. Tú no digas nada, que yo diré que llovía.", NULL }, /* mateDefeat */
  },
  { /* vera */
    { "¿Guiñote? Aquí también sé poner cara de póker.", "Veamos qué tal lees la mesa. Yo ya te he leído a ti.", "Hola. Tienes cara de llevar una mano malísima. Y eso que aún no hemos repartido.", "Juguemos. Prometo no contar cartas. Demasiado." }, /* hello */
    { "Esa carta me cambia los planes.", "Interesante. Dame un segundo, que calculo probabilidades.", "Mmm. Sesenta y dos por ciento. Más o menos.", "Chist. Estoy leyendo tu lenguaje corporal." }, /* think */
    { "Esta me la apunto.", "Fichas a mi lado de la mesa.", "Gracias por la donación.", "Mía. Ni lo dudes." }, /* win */
    { "¡Bote gordo! Me lo llevo todo.", "Esto en el póker se llama ir con todo. Y lo he ganado.", "¡Ay, qué rico! Con esto me pago un bolso nuevo.", "¡Premio gordo! Perdona, me ha salido la de Las Vegas que llevo dentro." }, /* bigWin */
    { "Fallo con triunfo. Nunca enseñes un as sin cubrirte.", "Te he cazado el farol. Triunfo, y para casa.", "Triunfo. Lo siento, cariño, son solo matemáticas.", "¿Ibas a por esos tantos? Qué tierno." }, /* cut */
    { "Me la has jugado bien.", "Buena lectura. Casi parece que sabes lo que haces.", "Vale. Te la dejo para que cojas confianza.", "Interesante. Lo apunto en mi libreta de debilidades. Las tuyas." }, /* lose */
    { "Vale, eso ha dolido. Me has cazado como a una novata.", "Me has pillado los tantos. Eso no estaba en mis cálculos.", "¡Mi as! Esto en Montecarlo no me pasa.", "Respira, Vera. Respira. Cara de póker." }, /* bigLose */
    { "¿Triunfo? Poco elegante. Pero efectivo.", "Me has fallado. Como mi último novio.", "Un triunfo para cuatro tantos. Qué derroche.", "Me fallas y encima sonríes. Me caes un poquito peor." }, /* trumped */
    { "Baza vacía. Ni para la propina del crupier.", "Cero tantos. Es como ir de farol sin nada.", "Esta baza vale lo que un chicle usado.", "Nada por aquí, nada por allá." }, /* zero */
    { "¡Veinte en {palo}! Se me va a escapar la sonrisa.", "¡Canto veinte en {palo}! Pareja servida.", "Veinte en {palo}. Y la cara de póker, intacta.", "Veinte en {palo}. Rey y sota: la pareja más estable que he tenido." }, /* twenty */
    { "¡Las cuarenta! A ver quién guarda ahora la cara de póker.", "¡Las cuarenta! Esto es un full de reyes, cariño.", "Las cuarenta. Puedes llorar, no te juzgo.", "¡Las cuarenta! En el casino esto me lo pagan con champán." }, /* forty */
    { "¿Cantas? Te tiembla la ceja cuando ligas pareja.", "Muy bien. Disfruta tus puntos mientras te duren.", "Qué bonito. ¿Quieres un aplauso o una servilleta?", "Cantas. Ya decía yo que te brillaban los ojos." }, /* youSing */
    { "Cambio el siete. Mejoro la mano gratis.", "El siete por el triunfo. En el póker esto sería trampa.", "Cambio. Lo llaman gestión de recursos.", "Fuera el siete. Las cartas pequeñas, a la calle." }, /* swap */
    { "Se acabó el mazo. Ahora se juega a cartas vistas, y ahí soy peligrosa.", "Arrastre. Se acabaron los faroles.", "Sin mazo. Ya sé exactamente lo que tienes. Bueno, casi.", "Arrastre. Mi parte favorita: la de contar." }, /* arrastre */
    { "Diez de últimas. La última carta siempre es la mía.", "Las de últimas son mías. Como en la última ronda de apuestas.", "Diez más. Así se cierra una mesa.", "Últimas para mí. El postre lo elijo yo." }, /* last */
    { "Las diez de últimas para ti. Bien rematado.", "Te dejo las de últimas. Es un regalo, no te acostumbres.", "Diez de últimas. Que no se te suba a la cabeza.", "Vale, el postre para ti. Yo estoy a dieta." }, /* lastLost */
    { "Nadie llega a ciento uno. Nos vamos de vueltas, con las fichas sobre la mesa.", "Mano sin ganador. Seguimos, que esto se pone interesante.", "De vueltas. Doble o nada: me encanta.", "Otra mano. La noche es joven." }, /* vueltas */
    { "Partida. Ha sido un placer leerte.", "Gano yo. Pero la casa siempre da otra oportunidad.", "Partida para mí. Te mando la factura por correo.", "Gané. No te sientas mal, a casi todos les pasa." }, /* endWin */
    { "Me has ganado. Por fin un rival que merece la pena.", "Bien jugado. Me debes una revancha.", "Me ganas. Voy a fingir que te he dejado.", "Partida para ti. Pero que conste que me estaba aburriendo." }, /* endLose */
    { "¿Necesitas una calculadora? Te presto la mía.", "Las cartas no se juegan solas, cielo.", "Tómate tu tiempo. Yo mientras me hago la manicura.", "El reloj corre. Y yo bostezo." }, /* hurry */
    { "En buenas. Ahora juego en serio.", "Ya estoy en buenas. Empieza la cuenta atrás.", "Buenas. Huele a victoria, y a perfume caro.", NULL }, /* buenas */
    { "¿Ya en buenas? Te estás confiando, y eso me gusta.", "Buenas para ti. Disfruta el momento.", "En buenas. No está mal para un principiante.", NULL }, /* playerBuenas */
    { "¿Tres seguidas? Vale, ahora tienes toda mi atención.", "Mala racha. En el casino ahora mismo cambiaría de mesa.", "Esto ya no es suerte. Bueno, sí, pero me duele igual.", NULL }, /* streak */
    { "Hoy te toca conmigo, pareja. Qué suerte tienes.", "Pareja, tú sígueme la jugada y pon cara de póker.", "Vamos juntos. Yo pongo el estilo, y tú, los ases.", NULL }, /* mateHello */
    { "¡Nuestra! Qué buena pareja hacemos.", "Para nosotros, cariño. Y sin despeinarnos.", "¡Eso es un equipo! Que aprendan ahí a los lados.", "¡Bote para nosotros! Digo, baza." }, /* mateWin */
    { "¡Bien cargada, pareja! Eso sí que es confianza.", "Mmm, qué detalle. Me encantan los regalos.", "¡Así me gusta, pareja! Todo a mi carta.", "Has apostado por mí y has ganado. Listeza se llama eso." }, /* mateLoad */
    { "Cariño, esa baza ya era nuestra. Nuestra.", "¿Me acabas de matar a mí? Respiro hondo y sigo.", "Pareja, el enemigo está a los lados. No enfrente.", NULL }, /* mateOops */
    { "Se la llevan. Sonríe, pareja, que no se note.", "Mala mano, pareja. Ya nos la cobraremos con intereses.", "Uf. Esa baza era preciosa. Era.", "Tranquilidad, pareja. Los faroles vienen luego." }, /* mateLose */
    { "¡Qué voz, pareja! Me has dejado sin palabras. Casi.", "¡Eso es cantar! Mira qué caras se les han quedado.", "¡Bravo, pareja! Un bis, por favor.", NULL }, /* mateSing */
    { "¡Ganamos! Tú y yo, pareja, a Las Vegas.", "Partida nuestra. Éramos demasiado elegantes para perder.", "¡Victoria! Brindemos, pareja, que invitan ellos.", NULL }, /* mateVictory */
    { "Hemos perdido, pareja. Pero con muchísima clase.", "Nos ganan. Negaré haber estado en esta mesa.", "Se acabó, pareja. La revancha la quiero para ayer.", NULL }, /* mateDefeat */
  },
  { /* dario */
    { "Soy Darío. En mi familia nos picamos tanto con el guiñote que hay primos que no se hablan.", "Aquí estoy. ¿Quién se llevará las diez de últimas?", "¡Buenas! Barajo yo, que tengo las manos calientes.", "Vamos allá, primo. Que gane el mejor. O sea, yo." }, /* hello */
    { "Déjame mirar una cosa.", "Uf, aquí hay que elegir bien, que me la juego.", "A ver, a ver. Que esta la pienso como si fuera la última.", "Espera, que lo consulto con la almohada. Rapidito." }, /* think */
    { "Va para este lado.", "Esta se queda conmigo, primo.", "Para el montón. ¡Y van!", "Esta me la guardo de recuerdo." }, /* win */
    { "¡Olé! ¡Esa baza vale más que el convite de la boda de mi prima!", "¡Ay, qué alegría! Esto lo celebro yo con palmas.", "¡Pero bueno! ¡Esto es una fiesta, primo!", "¡Toma, toma y toma! Que se entere mi tío." }, /* bigWin */
    { "¡Te lo fallo! Eso pasa por soltar el as tan alegre.", "¡Triunfo! Lo siento, primo, aquí se viene a ganar.", "¡Zasca! Este triunfo lo tenía guardado para ti.", "¡Fallo, y para casa! Ni lo has visto venir." }, /* cut */
    { "Esa ha sido buena.", "Vale, esa no la vi venir.", "Bueno, bueno. Una no es ninguna.", "Te la dejo, que hoy estoy generoso." }, /* lose */
    { "¡Mis tantos! ¡Me los has robado delante de mis narices!", "Ay, que se me va lo bueno. Mi abuela me estaría riñendo ahora mismo.", "¡Mi as! ¡Con lo que yo lo quería!", "Ay, ay, ay. Esto no se lo cuento a nadie." }, /* bigLose */
    { "¿Me fallas? Eso no se le hace a un amigo.", "Con triunfo, ¿eh? Me la apunto para la revancha.", "¡Hombre! Fallarme a mí, que te invité a la boda.", "Qué falta de cariño, primo. Qué falta de cariño." }, /* trumped */
    { "Baza de cuatro duros. Ni para pipas.", "Cero tantos. Esto parece mi cartera a final de mes.", "Ni un tanto. Más sosa que una boda sin música.", "Nada. Para este viaje no hacían falta alforjas." }, /* zero */
    { "¡Veinte en {palo}! Me acaba de alegrar la tarde.", "¡Canto veinte en {palo}! Ahí estaban mi rey y mi sota, de la mano.", "¡Veinte en {palo}! Esto ya huele a fiesta.", "¡Veinte en {palo}, primo! ¡Que suenen las palmas!" }, /* twenty */
    { "¡Las cuarenta! Esta sí que la voy a apuntar bien grande.", "¡Las cuarenta! Ahora sí que hay fiesta.", "¡Las cuarenta! ¡Que traigan la guitarra!", "¡Las cuarenta! Esto se lo cuento a toda la familia, primos incluidos." }, /* forty */
    { "¿Cantas? Ni que estuviéramos en una boda.", "Vaya cante. Te ha salido con arte, no te lo niego.", "Canta, canta. Pero con más arte, primo.", "¿Ese cante? Mi tía canta mejor, y está afónica." }, /* youSing */
    { "Cambio el siete. Pequeñito, pero matón.", "El siete por el triunfo. Esto mi tío lo hacía con los ojos cerrados.", "¡Cambiazo! Y con una sonrisa.", "El siete se va de paseo. El triunfo, para mí." }, /* swap */
    { "Se acabó el mazo. Ahora a arrastrar, que aquí se ve quién sabe.", "Arrastre. Ahora se canta la verdad.", "Sin mazo, primo. Ahora, de frente y sin trampa.", "Arrastre. Aquí ya no hay donde esconderse." }, /* arrastre */
    { "¡Las diez de últimas! El remate, como en las buenas fiestas.", "¡Y las de últimas, para casa! Olé.", "¡Diez de últimas! El broche de oro.", "La última, la más bonita. Y es mía." }, /* last */
    { "Las de últimas para ti. Te las regalo, por ser tú.", "Hasta las de últimas me quitas. Qué tarde llevo.", "Llévate las diez. Pero que sepas que me duelen.", "Las diez para ti. Lo apunto en la libreta de las revanchas." }, /* lastLost */
    { "Nadie llega. ¡De vueltas! Que esto en mi familia no se deja así.", "Otra mano, primo. Los puntos se quedan, y el pique también.", "¡De vueltas! Esto se alarga más que una boda de tres días.", "Otra. Aquí nadie se levanta de la mesa sin ganador." }, /* vueltas */
    { "¡Gané! Esta se la cuento a toda la familia.", "Partida para mí. Cuando quieras, la revancha.", "¡Olé y olé! ¡Partida para Darío!", "Ganada, primo. No llores, que te invito a algo." }, /* endWin */
    { "Me has ganado. No se lo digas a mi primo, que se ríe.", "Buena partida. La próxima, te la devuelvo.", "Me ganas. Hoy las cartas venían de tu boda, no de la mía.", "Bien jugado, primo. Me quito el sombrero, aunque no lleve." }, /* endLose */
    { "Primo, ¿tiras o te traigo una silla más cómoda?", "Venga, que se nos acaba la fiesta.", "¡Que tire alguien, por favor!", "¿Tanto te lo piensas? Ni que fueras a pedir la mano." }, /* hurry */
    { "¡En buenas! Ya huele a victoria.", "¡Buenas, primo! Ahora empieza lo bueno.", "Ya estoy en buenas. Que vaya preparando las palmas la familia.", NULL }, /* buenas */
    { "¿Ya en buenas? Tranquilo, que aún te alcanzo.", "Buenas para ti. Pero la fiesta no ha acabado.", "En buenas, ¿eh? No te vengas arriba.", NULL }, /* playerBuenas */
    { "¿Otra más? Primo, déjame alguna.", "Tres seguidas. Esto no es suerte, es brujería.", "Me estás desplumando como a un pollo de feria.", NULL }, /* streak */
    { "¡Vamos juntos, pareja! ¡Esto va a ser una fiesta!", "Pareja, tú y yo como en las bodas: los últimos en irnos.", "¡Qué bien, contigo! Venga, que hoy ganamos con palmas.", NULL }, /* mateHello */
    { "¡Olé nosotros, pareja!", "¡Toma, toma! ¡Que suene la música, que es nuestra!", "¡Vaya equipo, pareja! ¡Esto es arte!", "¡Para casa, pareja! ¡Y van sobrados de disgusto!" }, /* mateWin */
    { "¡Bien cargada, pareja! ¡Qué arte tienes!", "¡Eso es, pareja! ¡Echa, echa, que no se desborda!", "¡Ay, qué regalo! Y sin ser mi cumpleaños.", "¡Qué bien me entiendes, pareja! Ni mi primo." }, /* mateLoad */
    { "¡Pareja, pareja! ¡Que esa era mía!", "¡Ay, que me has matado tú! ¡Eso no se hace en familia!", "¿Pero tú con quién vas, pareja? ¡Que soy yo!", NULL }, /* mateOops */
    { "Ay, pareja, que se nos llevan el convite.", "Nada, pareja, la próxima es nuestra. Palabra.", "¡Qué dolor, pareja! Eso pica más que una guindilla.", "Se la llevan. Pero la alegría no nos la quitan, pareja." }, /* mateLose */
    { "¡Olé, olé y olé, pareja! ¡Qué cante!", "¡Ese cante, pareja! ¡Que saquen las palmas!", "¡Así se canta! ¡Mi tía te contrata para la boda!", NULL }, /* mateSing */
    { "¡Ganamos, pareja! ¡Esta noche hay fiesta!", "¡Victoria! ¡Dame un abrazo, pareja!", "¡Olé qué pareja! ¡Esto lo celebramos tres días!", NULL }, /* mateVictory */
    { "Hemos perdido, pareja. Pero lo bien que lo hemos pasado.", "Nos han ganado. Venga, pareja, que te invito a unas aceitunas.", "Qué pena, pareja. La próxima, con más arte.", NULL }, /* mateDefeat */
  },
};
static const char *TU_FRASES[2][2] = {
    { "¡Veinte en {palo}!", "¡Canto veinte en {palo}!" }, /* twenty */
    { "¡Las cuarenta!", "¡Canto las cuarenta!" }, /* forty */
};
