// Langue de l'interface. Fichier de traductions : français → anglais, espagnol, portugais.
#include "Lang.h"
#include "AppFolder.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <unordered_map>

namespace lang {
namespace {

struct Row {
    const char* fr;
    const char* other[3];  // anglais, espagnol, portugais
};

const Row kRows[] = {
    {"ÉCOUTER", {"LISTEN", "ESCUCHAR", "OUVIR"}},
    {"Licence", {"Licence", "Licencia", "Licença"}},
    {"SORTIE AUDIO", {"AUDIO OUTPUT", "SALIDA DE AUDIO", "SAÍDA DE ÁUDIO"}},
    {"Normale", {"Normal", "Normal", "Normal"}},
    {"Grande", {"Large", "Grande", "Grande"}},
    {"Très grande", {"Extra large", "Muy grande", "Muito grande"}},
    {"Taille des écritures", {"Text size", "Tamaño del texto", "Tamanho do texto"}},
    {"Agrandit les écritures de tout le logiciel. S'il manque de place, le texte rapetisse un peu.", {"Makes all the text in the software bigger. Where space is short, the text shrinks a little.", "Agranda todos los textos del programa. Si falta espacio, el texto se reduce un poco.", "Aumenta todos os textos do programa. Se faltar espaço, o texto diminui um pouco."}},
    {"Signature automatique", {"Automatic time signature", "Compás automático", "Compasso automático"}},
    {"Le logiciel reconnaît la mesure de chaque loop (4/4, 3/4, 6/8) et règle la signature tout seul.", {"The software recognises the time signature of each loop (4/4, 3/4, 6/8) and sets it by itself.", "El programa reconoce el compás de cada loop (4/4, 3/4, 6/8) y lo ajusta solo.", "O programa reconhece o compasso de cada loop (4/4, 3/4, 6/8) e ajusta sozinho."}},
    {"Carte son", {"Sound card", "Tarjeta de sonido", "Placa de som"}},
    {"Dans un logiciel de musique, la carte son se règle dans ce logiciel (Préférences › Audio).", {"Inside a music program, the sound card is set in that program (Preferences › Audio).", "Dentro de un programa de música, la tarjeta de sonido se ajusta en ese programa (Preferencias › Audio).", "Dentro de um programa de música, a placa de som é ajustada nesse programa (Preferências › Áudio)."}},
    {"Pilote", {"Driver", "Controlador", "Driver"}},
    {"Windows : WASAPI (Windows Audio), DirectSound ou ASIO (le plus rapide). Mac : CoreAudio.", {"Windows: WASAPI (Windows Audio), DirectSound or ASIO (the fastest). Mac: CoreAudio.", "Windows: WASAPI (Windows Audio), DirectSound o ASIO (el más rápido). Mac: CoreAudio.", "Windows: WASAPI (Windows Audio), DirectSound ou ASIO (o mais rápido). Mac: CoreAudio."}},
    {"La sortie qui joue les loops (carte son, casque, table de mixage USB).", {"The output that plays the loops (sound card, headphones, USB mixer).", "La salida que reproduce los loops (tarjeta de sonido, auriculares, mezclador USB).", "A saída que toca os loops (placa de som, fones, mesa de som USB)."}},
    {"Sorties", {"Outputs", "Salidas", "Saídas"}},
    {"Paire de sorties de la carte son (1-2, 3-4…), par exemple vers la console de l'église.", {"Pair of sound card outputs (1-2, 3-4…), for example to the church mixing desk.", "Par de salidas de la tarjeta (1-2, 3-4…), por ejemplo hacia la consola de la iglesia.", "Par de saídas da placa (1-2, 3-4…), por exemplo para a mesa da igreja."}},
    {"Fréquence", {"Sample rate", "Frecuencia", "Frequência"}},
    {"44100 ou 48000 Hz conviennent. Même valeur que la console si possible.", {"44100 or 48000 Hz are fine. Same value as the mixing desk if possible.", "44100 o 48000 Hz sirven. El mismo valor que la consola si es posible.", "44100 ou 48000 Hz servem. O mesmo valor da mesa se possível."}},
    {"Tampon", {"Buffer", "Búfer", "Buffer"}},
    {"Plus petit : réaction plus rapide. Plus grand : plus sûr si le son craque. 256 est un bon choix.", {"Smaller: faster response. Larger: safer if the sound crackles. 256 is a good choice.", "Más pequeño: respuesta más rápida. Más grande: más seguro si el sonido cruje. 256 es una buena opción.", "Menor: resposta mais rápida. Maior: mais seguro se o som estalar. 256 é uma boa escolha."}},
    {"Réglages du pilote", {"Driver settings", "Ajustes del controlador", "Ajustes do driver"}},
    {"Fenêtre du pilote ASIO de la carte son (tampon, sorties).", {"The sound card's ASIO driver window (buffer, outputs).", "Ventana del controlador ASIO de la tarjeta (búfer, salidas).", "Janela do driver ASIO da placa (buffer, saídas)."}},
    {"Son de test", {"Test sound", "Sonido de prueba", "Som de teste"}},
    {"Un bip court sur la sortie choisie, pour vérifier le branchement.", {"A short beep on the chosen output, to check the connection.", "Un pitido corto en la salida elegida, para comprobar la conexión.", "Um bipe curto na saída escolhida, para verificar a ligação."}},
    {"Aucune carte son ouverte : choisissez une carte son ci-dessus.", {"No sound card open: choose a sound card above.", "Ninguna tarjeta de sonido abierta: elija una arriba.", "Nenhuma placa de som aberta: escolha uma acima."}},
    {"échantillons", {"samples", "muestras", "amostras"}},
    {"Annuler", {"Cancel", "Cancelar", "Cancelar"}},
    {"Remplacer", {"Replace", "Reemplazar", "Substituir"}},
    {"Renommer", {"Rename", "Renombrar", "Renomear"}},
    {"Supprimer", {"Delete", "Eliminar", "Excluir"}},
    {"Nouveau nom :", {"New name:", "Nuevo nombre:", "Novo nome:"}},
    {"Attrapez la forme d'onde et déposez-la sur une piste de votre logiciel de musique", {"Grab the waveform and drop it on a track in your music software", "Arrastra la forma de onda y suéltala en una pista de tu software de música", "Arraste a forma de onda e solte-a numa faixa do seu software de música"}},
    {"Choisissez une loop, ou déposez un fichier WAV / MP3 ici", {"Choose a loop, or drop a WAV / MP3 file here", "Elige un loop o suelta aquí un archivo WAV / MP3", "Escolha um loop ou solte aqui um arquivo WAV / MP3"}},
    {"GLISSER VERS VOTRE LOGICIEL  >>", {"DRAG TO YOUR DAW  >>", "ARRASTRAR A TU DAW  >>", "ARRASTAR PARA SUA DAW  >>"}},
    {"Rechercher une loop…", {"Search a loop…", "Buscar un loop…", "Buscar um loop…"}},
    {"Choisir le dossier de vos loops : elles sont toutes analysées et classées par style", {"Choose your loops folder: they are all analysed and sorted by style", "Elige la carpeta de tus loops: se analizan y se ordenan por estilo", "Escolha a pasta dos seus loops: todos são analisados e organizados por estilo"}},
    {"Ouvrir un fichier WAV ou MP3", {"Open a WAV or MP3 file", "Abrir un archivo WAV o MP3", "Abrir um arquivo WAV ou MP3"}},
    {"Créer un nouveau style", {"Create a new style", "Crear un nuevo estilo", "Criar um novo estilo"}},
    {"Copier des loops (WAV, MP3) dans un style", {"Copy loops (WAV, MP3) into a style", "Copiar loops (WAV, MP3) en un estilo", "Copiar loops (WAV, MP3) para um estilo"}},
    {"★ Favoris", {"★ Favourites", "★ Favoritos", "★ Favoritos"}},
    {"Favoris", {"Favourites", "Favoritos", "Favoritos"}},
    {"MES LOOPS", {"MY LOOPS", "MIS LOOPS", "MEUS LOOPS"}},
    {"Choisir un dossier…", {"Choose a folder…", "Elegir una carpeta…", "Escolher uma pasta…"}},
    {"Ajouter la loop qui joue à vos favoris (ou l'en retirer)", {"Add the playing loop to your favourites (or remove it)", "Añadir el loop que suena a tus favoritos (o quitarlo)", "Adicionar o loop que está tocando aos seus favoritos (ou retirá-lo)"}},
    {"FAVORI", {"FAVOURITE", "FAVORITO", "FAVORITO"}},
    {"★ FAVORI", {"★ FAVOURITE", "★ FAVORITO", "★ FAVORITO"}},
    {"☆ FAVORI", {"☆ FAVOURITE", "☆ FAVORITO", "☆ FAVORITO"}},
    {"licence nécessaire", {"licence required", "licencia necesaria", "licença necessária"}},
    {"bibliothèque intégrée introuvable", {"built-in library not found", "biblioteca incluida no encontrada", "biblioteca incluída não encontrada"}},
    {"fichier abîmé", {"damaged file", "archivo dañado", "arquivo danificado"}},
    {"analyse interrompue", {"analysis interrupted", "análisis interrumpido", "análise interrompida"}},
    {"WAV contenant du MP3", {"WAV containing MP3", "WAV que contiene MP3", "WAV contendo MP3"}},
    {"Autres", {"Others", "Otros", "Outros"}},
    {"Percussions", {"Percussion", "Percusiones", "Percussões"}},
    {"Nouveau style", {"New style", "Nuevo estilo", "Novo estilo"}},
    {"Nouveau style…", {"New style…", "Nuevo estilo…", "Novo estilo…"}},
    {"Nom du style :", {"Style name:", "Nombre del estilo:", "Nome do estilo:"}},
    {"Loops à copier dans « ", {"Loops to copy into « ", "Loops para copiar en « ", "Loops para copiar em « "}},
    {"Importer dans le style…", {"Import into style…", "Importar al estilo…", "Importar para o estilo…"}},
    {"Dossier de vos loops", {"Your loops folder", "Carpeta de tus loops", "Pasta dos seus loops"}},
    {"Ouvrir une loop", {"Open a loop", "Abrir un loop", "Abrir um loop"}},
    {"Toutes les loops", {"All loops", "Todos los loops", "Todos os loops"}},
    {"Non classés", {"Unsorted", "Sin clasificar", "Sem estilo"}},
    {"Renommer ce style…", {"Rename this style…", "Renombrar este estilo…", "Renomear este estilo…"}},
    {"Importer des loops dans ce style…", {"Import loops into this style…", "Importar loops a este estilo…", "Importar loops para este estilo…"}},
    {"Ouvrir le dossier", {"Open folder", "Abrir la carpeta", "Abrir a pasta"}},
    {"Supprimer ce style (ses loops vont dans « Non classés »)", {"Delete this style (its loops go to « Unsorted »)", "Eliminar este estilo (sus loops pasan a « Sin clasificar »)", "Excluir este estilo (os loops vão para « Sem estilo »)"}},
    {"Renommer le style", {"Rename style", "Renombrar el estilo", "Renomear o estilo"}},
    {"illisible (survoler)", {"unreadable (hover)", "ilegible (pasa el ratón)", "ilegível (passe o mouse)"}},
    {"Illisible : ", {"Unreadable: ", "Ilegible: ", "Ilegível: "}},
    {"☆  Retirer des favoris", {"☆  Remove from favourites", "☆  Quitar de favoritos", "☆  Remover dos favoritos"}},
    {"★  Ajouter aux favoris", {"★  Add to favourites", "★  Añadir a favoritos", "★  Adicionar aos favoritos"}},
    {"Ranger dans le style", {"Move to style", "Mover al estilo", "Mover para o estilo"}},
    {"Montrer le fichier", {"Show file", "Mostrar el archivo", "Mostrar o arquivo"}},
    {"Analyse de la loop… (tempo, percussions, séparation)", {"Analysing the loop… (tempo, drums, separation)", "Analizando el loop… (tempo, percusiones, separación)", "Analisando o loop… (andamento, percussões, separação)"}},
    {"Bienvenue dans African Loops Pro", {"Welcome to African Loops Pro", "Bienvenido a African Loops Pro", "Bem-vindo ao African Loops Pro"}},
    {"Nouvelles loops : ", {"New loops: ", "Nuevos loops: ", "Novos loops: "}},
    {"Analyse du dossier… ", {"Analysing folder… ", "Analizando la carpeta… ", "Analisando a pasta… "}},
    {"Fait une seule fois : ensuite chaque loop se charge aussitôt", {"Done only once: then every loop loads instantly", "Se hace una sola vez: luego cada loop carga al instante", "Feito uma única vez: depois cada loop carrega na hora"}},
    {"Cliquez sur DOSSIER pour choisir le dossier de vos loops.\nElles seront analysées (tempo, percussions) et classées par style.", {"Click FOLDER to choose your loops folder.\nThey will be analysed (tempo, drums) and sorted by style.", "Haz clic en CARPETA para elegir la carpeta de tus loops.\nSe analizarán (tempo, percusiones) y se ordenarán por estilo.", "Clique em PASTA para escolher a pasta dos seus loops.\nEles serão analisados (andamento, percussões) e organizados por estilo."}},
    {"Aucune loop", {"No loops", "Ningún loop", "Nenhum loop"}},
    {"DOSSIER", {"FOLDER", "CARPETA", "PASTA"}},
    {"+ FICHIER", {"+ FILE", "+ ARCHIVO", "+ ARQUIVO"}},
    {"+ STYLE", {"+ STYLE", "+ ESTILO", "+ ESTILO"}},
    {"IMPORTER", {"IMPORT", "IMPORTAR", "IMPORTAR"}},
    {"Tempo : glissez vers le haut ou le bas, double-cliquez pour le taper. ORIGINAL allumé : la loop joue à son propre tempo.", {"Tempo: drag up or down, double-click to type it. ORIGINAL on: the loop plays at its own tempo.", "Tempo: arrastra hacia arriba o abajo, doble clic para escribirlo. ORIGINAL encendido: el loop suena a su propio tempo.", "Andamento: arraste para cima ou para baixo, clique duas vezes para digitar. ORIGINAL aceso: o loop toca no seu próprio andamento."}},
    {"Global BPM", {"Global BPM", "BPM global", "BPM global"}},
    {"Tempo (40 à 240) :", {"Tempo (40 to 240):", "Tempo (40 a 240):", "Andamento (40 a 240):"}},
    {"Attrapez le numéro de la piste pour la déposer seule dans votre logiciel", {"Grab the track number to drop this track alone into your software", "Arrastra el número de la pista para soltarla sola en tu software", "Arraste o número da faixa para soltá-la sozinha no seu software"}},
    {"Allumé : la loop joue à son tempo d'origine", {"On: the loop plays at its original tempo", "Encendido: el loop suena a su tempo original", "Aceso: o loop toca no seu andamento original"}},
    {"Allumé : suit le tempo et la lecture de votre logiciel de musique", {"On: follows the tempo and transport of your music software", "Encendido: sigue el tempo y la reproducción de tu software de música", "Aceso: segue o andamento e a reprodução do seu software de música"}},
    {"Ableton Link : Ableton et les autres logiciels Link prennent le tempo de chaque loop, avec les mêmes mesures et le départ ensemble", {"Ableton Link: Ableton and other Link apps take each loop's tempo, with the same bars and starting together", "Ableton Link: Ableton y las demás apps Link toman el tempo de cada loop, con los mismos compases y arrancando juntos", "Ableton Link: o Ableton e os outros apps Link pegam o andamento de cada loop, com os mesmos compassos e começando juntos"}},
    {"MIX BUS : égaliseur, compresseur et limiteur du mix. Un clic l'allume et ouvre sa page, un autre l'éteint", {"MIX BUS: EQ, compressor and limiter on the mix. One click turns it on and opens its page, another turns it off", "MIX BUS: ecualizador, compresor y limitador de la mezcla. Un clic lo enciende y abre su página, otro lo apaga", "MIX BUS: equalizador, compressor e limitador da mixagem. Um clique liga e abre a página, outro desliga"}},
    {"Réverbération et envoi de chaque piste (ouvre la page)", {"Reverb and send for each track (opens the page)", "Reverb y envío de cada pista (abre la página)", "Reverb e envio de cada faixa (abre a página)"}},
    {"Chorus, flanger, phaser, trémolo et écho (ouvre la page)", {"Chorus, flanger, phaser, tremolo and echo (opens the page)", "Chorus, flanger, phaser, trémolo y eco (abre la página)", "Chorus, flanger, phaser, trêmolo e eco (abre a página)"}},
    {"Fondus et fondu enchaîné (ouvre la page)", {"Fades and crossfade (opens the page)", "Fundidos y fundido cruzado (abre la página)", "Fades e crossfade (abre a página)"}},
    {"Enregistrer tout : la loop, le tempo, le mixer et les effets", {"Save everything: the loop, tempo, mixer and effects", "Guardar todo: el loop, el tempo, el mezclador y los efectos", "Salvar tudo: o loop, o andamento, o mixer e os efeitos"}},
    {"Rappeler un setup enregistré", {"Recall a saved setup", "Cargar un setup guardado", "Carregar um setup salvo"}},
    {"Filtre passe-bas : enlève les aigus", {"Low-pass filter: removes highs", "Filtro paso bajo: quita los agudos", "Filtro passa-baixa: tira os agudos"}},
    {"Filtre passe-haut : enlève les graves", {"High-pass filter: removes lows", "Filtro paso alto: quita los graves", "Filtro passa-alta: tira os graves"}},
    {"Chaleur : saturation douce", {"Warmth: soft saturation", "Calidez: saturación suave", "Calor: saturação suave"}},
    {"En haut : la mesure — 3/4 rejoue chaque mesure en valse, 6/8 lui donne un balancement ternaire. En bas : la vitesse (normale, deux fois plus vite, deux fois plus lent)", {"Top: the meter — 3/4 replays each bar as a waltz, 6/8 gives it a triple swing. Bottom: the speed (normal, twice as fast, twice as slow)", "Arriba: el compás — 3/4 toca cada compás como un vals, 6/8 le da un balanceo ternario. Abajo: la velocidad (normal, el doble de rápido, el doble de lento)", "Em cima: o compasso — 3/4 toca cada compasso como uma valsa, 6/8 dá um balanço ternário. Embaixo: a velocidade (normal, duas vezes mais rápido, duas vezes mais lento)"}},
    {"Ouvrir les paramètres (langue)", {"Open settings (language)", "Abrir ajustes (idioma)", "Abrir configurações (idioma)"}},
    {"LANGUE", {"LANGUAGE", "IDIOMA", "IDIOMA"}},
    {"ENREGISTRER SETUP", {"SAVE SETUP", "GUARDAR SETUP", "SALVAR SETUP"}},
    {"MES SETUPS  ▾", {"MY SETUPS  ▾", "MIS SETUPS  ▾", "MEUS SETUPS  ▾"}},
    {"Mon setup", {"My setup", "Mi setup", "Meu setup"}},
    {"Enregistrer le setup", {"Save setup", "Guardar el setup", "Salvar o setup"}},
    {"Nom du setup (la loop, le tempo, le mixer et les effets sont gardés) :", {"Setup name (the loop, tempo, mixer and effects are kept):", "Nombre del setup (se guardan el loop, el tempo, el mezclador y los efectos):", "Nome do setup (o loop, o andamento, o mixer e os efeitos são salvos):"}},
    {"Setup existant", {"Existing setup", "Setup existente", "Setup existente"}},
    {"Remplacer le setup « ", {"Replace setup « ", "¿Reemplazar el setup « ", "Substituir o setup « "}},
    {" » ?", {" »?", " »?", " »?"}},
    {"CHARGER UN SETUP", {"LOAD A SETUP", "CARGAR UN SETUP", "CARREGAR UM SETUP"}},
    {"Aucun setup enregistré pour l'instant", {"No setup saved yet", "Aún no hay setups guardados", "Nenhum setup salvo ainda"}},
    {"Ouvrir le dossier des setups", {"Open the setups folder", "Abrir la carpeta de setups", "Abrir a pasta dos setups"}},
    {"Supprimer le setup", {"Delete setup", "Eliminar el setup", "Excluir o setup"}},
    {"Supprimer « ", {"Delete « ", "¿Eliminar « ", "Excluir « "}},
    {"Renommer le setup", {"Rename setup", "Renombrar el setup", "Renomear o setup"}},
    {" Hz  -  8 pistes", {" Hz  -  8 tracks", " Hz  -  8 pistas", " Hz  -  8 faixas"}},
    {"  -  Ableton Link : ", {"  -  Ableton Link: ", "  -  Ableton Link: ", "  -  Ableton Link: "}},
    {"  -  LINK : au tempo du DAW", {"  -  LINK: at the DAW's tempo", "  -  LINK: al tempo del DAW", "  -  LINK: no andamento da DAW"}},
    {"LINK : les loops prennent le tempo de votre DAW et suivent son Play et ses mesures", {"LINK: the loops take your DAW's tempo and follow its Play and bars", "LINK: los loops toman el tempo de tu DAW y siguen su Play y sus compases", "LINK: os loops pegam o andamento da sua DAW e seguem o Play e os compassos dela"}},
    {"Allumé : chaque loop joue à son propre tempo (LINK allumé : le tempo du DAW)", {"On: each loop plays at its own tempo (LINK on: the DAW's tempo)", "Encendido: cada loop suena a su propio tempo (LINK encendido: el tempo del DAW)", "Aceso: cada loop toca no seu próprio andamento (LINK aceso: o andamento da DAW)"}},
    {"en attente d'un autre logiciel", {"waiting for another app", "esperando otra app", "aguardando outro app"}},
    {" logiciels", {" apps", " apps", " apps"}},
    {" logiciel", {" app", " app", " app"}},
    {"  -  calé sur le logiciel hôte", {"  -  synced to the host", "  -  sincronizado con el host", "  -  sincronizado com o host"}},
    {"BIBLIOTHÈQUE DE LOOPS", {"LOOP LIBRARY", "BIBLIOTECA DE LOOPS", "BIBLIOTECA DE LOOPS"}},
    {"RETOUR AU MIXER", {"BACK TO MIXER", "VOLVER AL MEZCLADOR", "VOLTAR AO MIXER"}},
    {"✕  RETOUR AU MIXER", {"✕  BACK TO MIXER", "✕  VOLVER AL MEZCLADOR", "✕  VOLTAR AO MIXER"}},
    {"RÉVERB", {"REVERB", "REVERB", "REVERB"}},
    {"MOTION  ·  ÉCHO", {"MOTION  ·  ECHO", "MOTION  ·  ECO", "MOTION  ·  ECO"}},
    {"EQ PAR PISTE", {"TRACK EQ", "EQ POR PISTA", "EQ POR FAIXA"}},
    {"MIX BUS : ACTIF (ÉGALISEUR, COMPRESSEUR, LIMITEUR)", {"MIX BUS: ON (EQ, COMPRESSOR, LIMITER)", "MIX BUS: ACTIVO (ECUALIZADOR, COMPRESOR, LIMITADOR)", "MIX BUS: ATIVO (EQUALIZADOR, COMPRESSOR, LIMITADOR)"}},
    {"Graves", {"Bass", "Graves", "Graves"}},
    {"Bas-médium", {"Low-mid", "Medios-graves", "Médio-grave"}},
    {"Haut-médium", {"High-mid", "Medios-agudos", "Médio-agudo"}},
    {"Aigus", {"Treble", "Agudos", "Agudos"}},
    {"Médium", {"Mid", "Medios", "Médios"}},
    {"Fréq. graves", {"Bass freq.", "Frec. graves", "Freq. graves"}},
    {"Seuil", {"Threshold", "Umbral", "Limiar"}},
    {"Ratio", {"Ratio", "Ratio", "Taxa"}},
    {"Attaque", {"Attack", "Ataque", "Ataque"}},
    {"Relâchement", {"Release", "Liberación", "Liberação"}},
    {"Plafond", {"Ceiling", "Techo", "Teto"}},
    {"Gain", {"Gain", "Ganancia", "Ganho"}},
    {"ACTIVE", {"ON", "ACTIVA", "ATIVA"}},
    {"ACTIF", {"ON", "ACTIVO", "ATIVO"}},
    {"ACTIFS", {"ON", "ACTIVOS", "ATIVOS"}},
    {"SALLE", {"HALL", "SALA", "SALA"}},
    {"ÉGLISE", {"CHURCH", "IGLESIA", "IGREJA"}},
    {"PLAQUE", {"PLATE", "PLACA", "PLACA"}},
    {"Niveau", {"Level", "Nivel", "Nível"}},
    {"Largeur", {"Width", "Anchura", "Largura"}},
    {"Taille", {"Size", "Tamaño", "Tamanho"}},
    {"Amorti", {"Damping", "Amortiguación", "Amortecimento"}},
    {"Pré-délai", {"Pre-delay", "Pre-retardo", "Pré-atraso"}},
    {"Coupe-bas", {"Low cut", "Corte graves", "Corte graves"}},
    {"Coupe-haut", {"High cut", "Corte agudos", "Corte agudos"}},
    {"TRÉMOLO", {"TREMOLO", "TRÉMOLO", "TRÊMOLO"}},
    {"Vitesse", {"Rate", "Velocidad", "Velocidade"}},
    {"Profondeur", {"Depth", "Profundidad", "Profundidade"}},
    {"Retour", {"Feedback", "Realimentación", "Realimentação"}},
    {"Mix", {"Mix", "Mezcla", "Mix"}},
    {"1/8 POINTÉE", {"1/8 DOTTED", "1/8 CON PUNTILLO", "1/8 PONTUADA"}},
    {"Entrée", {"Fade in", "Entrada", "Entrada"}},
    {"Sortie", {"Fade out", "Salida", "Saída"}},
    {"Durée", {"Length", "Duración", "Duração"}},
    {"ÉGALISEUR 4 BANDES  ·  MASTER", {"4-BAND EQ  ·  MASTER", "ECUALIZADOR 4 BANDAS  ·  MASTER", "EQUALIZADOR 4 BANDAS  ·  MASTER"}},
    {"MODULATION", {"MODULATION", "MODULACIÓN", "MODULAÇÃO"}},
    {"COMPRESSEUR", {"COMPRESSOR", "COMPRESOR", "COMPRESSOR"}},
    {"LIMITEUR", {"LIMITER", "LIMITADOR", "LIMITADOR"}},
    {"RÉDUCTION", {"REDUCTION", "REDUCCIÓN", "REDUÇÃO"}},
    {"RÉVERBÉRATION", {"REVERB", "REVERBERACIÓN", "REVERBERAÇÃO"}},
    {"RÉGLAGES DE LA RÉVERBÉRATION", {"REVERB SETTINGS", "AJUSTES DE LA REVERB", "AJUSTES DA REVERB"}},
    {"ENVOI DE CHAQUE PISTE VERS LA RÉVERB", {"SEND FROM EACH TRACK TO THE REVERB", "ENVÍO DE CADA PISTA A LA REVERB", "ENVIO DE CADA FAIXA PARA A REVERB"}},
    {"ÉCHO CALÉ SUR LE TEMPO", {"TEMPO-SYNCED ECHO", "ECO SINCRONIZADO AL TEMPO", "ECO SINCRONIZADO AO ANDAMENTO"}},
    {"PISTE", {"TRACK", "PISTA", "FAIXA"}},
    {"GRAVES", {"BASS", "GRAVES", "GRAVES"}},
    {"MÉDIUM", {"MID", "MEDIOS", "MÉDIOS"}},
    {"AIGUS", {"TREBLE", "AGUDOS", "AGUDOS"}},
    {"FONDUS AU DÉPART ET À L'ARRÊT", {"FADE IN AND FADE OUT", "FUNDIDOS AL INICIAR Y AL PARAR", "FADES NO INÍCIO E NA PARADA"}},
    {"FONDU ENCHAÎNÉ ENTRE DEUX LOOPS", {"CROSSFADE BETWEEN TWO LOOPS", "FUNDIDO CRUZADO ENTRE DOS LOOPS", "CROSSFADE ENTRE DOIS LOOPS"}},
    {"Quand vous choisissez une autre loop pendant la lecture, l'ancienne s'efface pendant que la nouvelle monte, à partir de la mesure suivante.", {"When you pick another loop during playback, the old one fades out while the new one fades in, from the next bar.", "Cuando eliges otro loop durante la reproducción, el anterior se desvanece mientras el nuevo sube, desde el compás siguiente.", "Quando você escolhe outro loop durante a reprodução, o antigo some enquanto o novo entra, a partir do compasso seguinte."}},
    {"PRÉ-DÉLAI ", {"PRE-DELAY ", "PRE-RETARDO ", "PRÉ-ATRASO "}},
    {"DURÉE ≈ ", {"LENGTH ≈ ", "DURACIÓN ≈ ", "DURAÇÃO ≈ "}},
    {"ENTRÉE", {"INTRO", "ENTRADA", "ENTRADA"}},
    {"SORTIE", {"OUT", "SALIDA", "SAÍDA"}},
    {" mesure", {" bar", " compás", " compasso"}},
    {" mesures", {" bars", " compases", " compassos"}},
    {"ce MP3 ne contient pas de son lisible (fichier abîmé ou mal nommé)", {"this MP3 has no readable sound (damaged or misnamed file)", "este MP3 no contiene sonido legible (archivo dañado o mal nombrado)", "este MP3 não contém som legível (arquivo danificado ou mal nomeado)"}},
    {"le décodeur MP3 n'arrive pas à lire ce fichier", {"the MP3 decoder cannot read this file", "el decodificador MP3 no puede leer este archivo", "o decodificador MP3 não consegue ler este arquivo"}},
    {"MP3 vide ou abîmé", {"empty or damaged MP3", "MP3 vacío o dañado", "MP3 vazio ou danificado"}},
    {"lecture du MP3 impossible", {"cannot read the MP3", "no se puede leer el MP3", "não é possível ler o MP3"}},
    {"MP3 vide", {"empty MP3", "MP3 vacío", "MP3 vazio"}},
    {"fichier introuvable", {"file not found", "archivo no encontrado", "arquivo não encontrado"}},
    {"fichier trop gros pour une loop", {"file too large for a loop", "archivo demasiado grande para un loop", "arquivo grande demais para um loop"}},
    {"impossible d'ouvrir le fichier", {"cannot open the file", "no se puede abrir el archivo", "não é possível abrir o arquivo"}},
    {"format non reconnu (WAV ou MP3)", {"unrecognised format (WAV or MP3)", "formato no reconocido (WAV o MP3)", "formato não reconhecido (WAV ou MP3)"}},
    {"lecture impossible", {"cannot read", "lectura imposible", "leitura impossível"}},
    {"fichier illisible", {"unreadable file", "archivo ilegible", "arquivo ilegível"}},
    {"ce fichier n'est pas un WAV valide", {"this is not a valid WAV file", "este archivo no es un WAV válido", "este arquivo não é um WAV válido"}},
    {"WAV invalide (fmt)", {"invalid WAV (fmt)", "WAV no válido (fmt)", "WAV inválido (fmt)"}},
    {"WAV invalide (données manquantes)", {"invalid WAV (missing data)", "WAV no válido (faltan datos)", "WAV inválido (dados ausentes)"}},
    {"WAV invalide (format)", {"invalid WAV (format)", "WAV no válido (formato)", "WAV inválido (formato)"}},
    {"WAV compressé abîmé", {"damaged compressed WAV", "WAV comprimido dañado", "WAV comprimido danificado"}},
    {"dossier introuvable", {"folder not found", "carpeta no encontrada", "pasta não encontrada"}},
    {"impossible d'écrire l'index dans le dossier", {"cannot write the index in the folder", "no se puede escribir el índice en la carpeta", "não é possível gravar o índice na pasta"}},
    {"ACTIVER", {"ACTIVATE", "ACTIVAR", "ATIVAR"}},
    {"COPIER", {"COPY", "COPIAR", "COPIAR"}},
    {"COLLER", {"PASTE", "PEGAR", "COLAR"}},
    {"ESSAYER 3 JOURS", {"TRY 3 DAYS", "PROBAR 3 DÍAS", "TESTAR 3 DIAS"}},
    {"Entrer la clé de licence", {"Enter the licence key", "Introducir la clave de licencia", "Inserir a chave de licença"}},
    {"AUTORISER LE LOGICIEL", {"AUTHORISE THE SOFTWARE", "AUTORIZAR EL SOFTWARE", "AUTORIZAR O SOFTWARE"}},
    {"Envoyez ce code à JB Praise (WhatsApp, e-mail...) :", {"Send this code to JB Praise (WhatsApp, e-mail...):", "Envía este código a JB Praise (WhatsApp, e-mail...):", "Envie este código para JB Praise (WhatsApp, e-mail...):"}},
    {"Collez ici la clé de licence reçue :", {"Paste the licence key you received here:", "Pega aquí la clave de licencia recibida:", "Cole aqui a chave de licença recebida:"}},
    {"Code copié : collez-le dans votre message à JB Praise.", {"Code copied: paste it into your message to JB Praise.", "Código copiado: pégalo en tu mensaje a JB Praise.", "Código copiado: cole-o na sua mensagem para JB Praise."}},
    {"Merci ! African Loops Pro est activé sur cet ordinateur.", {"Thank you! African Loops Pro is activated on this computer.", "¡Gracias! African Loops Pro está activado en este ordenador.", "Obrigado! African Loops Pro está ativado neste computador."}},
    {"La démo de 3 jours est terminée. Activez le logiciel pour continuer.", {"The 3-day demo has ended. Activate the software to continue.", "La demo de 3 días ha terminado. Activa el software para continuar.", "A demo de 3 dias terminou. Ative o software para continuar."}},
    {"Pas encore de clé ? Envoyez votre code à JB Praise pour acheter votre licence.", {"No key yet? Send your code to JB Praise to buy your licence.", "¿Aún no tienes clave? Envía tu código a JB Praise para comprar tu licencia.", "Ainda sem chave? Envie seu código para JB Praise para comprar sua licença."}},
    {"Une clé = un ordinateur. Aucune connexion Internet n'est nécessaire.", {"One key = one computer. No Internet connection needed.", "Una clave = un ordenador. No hace falta conexión a Internet.", "Uma chave = um computador. Nenhuma conexão com a Internet é necessária."}},
    {"La même clé active la version seule et le plugin.", {"The same key activates the standalone app and the plugin.", "La misma clave activa la versión independiente y el plugin.", "A mesma chave ativa a versão independente e o plugin."}},
    {"DÉMO", {"DEMO", "DEMO", "DEMO"}},
    {"J", {"D", "D", "D"}},
    {"Collez d'abord la clé de licence.", {"Paste the licence key first.", "Pega primero la clave de licencia.", "Cole primeiro a chave de licença."}},
    {"Cette clé n'est pas valable pour cet ordinateur. Vérifiez qu'elle est complète, ou redemandez-la avec le code affiché.", {"This key is not valid for this computer. Check that it is complete, or ask for it again with the code shown.", "Esta clave no es válida para este ordenador. Comprueba que esté completa o pídela de nuevo con el código mostrado.", "Esta chave não é válida para este computador. Verifique se está completa ou peça-a de novo com o código mostrado."}},
    {"Impossible d'enregistrer la licence sur cet ordinateur (droits d'écriture refusés).", {"Cannot save the licence on this computer (write permission denied).", "No se puede guardar la licencia en este ordenador (permiso de escritura denegado).", "Não é possível salvar a licença neste computador (permissão de gravação negada)."}},
    {"  -  Ableton prend le tempo des loops", {"  -  Ableton takes the loops' tempo", "  -  Ableton toma el tempo de los loops", "  -  o Ableton pega o andamento dos loops"}},
    {"  -  activez LINK dans Ableton pour qu'il prenne le tempo des loops", {"  -  turn on LINK in Ableton so it takes the loops' tempo", "  -  activa LINK en Ableton para que tome el tempo de los loops", "  -  ative o LINK no Ableton para ele pegar o andamento dos loops"}},
    {"Allumé : Ableton prend le tempo de chaque loop (Link activé dans Ableton)", {"On: Ableton takes each loop's tempo (Link turned on in Ableton)", "Encendido: Ableton toma el tempo de cada loop (Link activado en Ableton)", "Aceso: o Ableton pega o andamento de cada loop (Link ativado no Ableton)"}},
    {"SET LIVE", {"SET LIVE", "SET EN VIVO", "SET AO VIVO"}},
    {"MES SETS  ▾", {"MY SETS  ▾", "MIS SETS  ▾", "MEUS SETS  ▾"}},
    {"+ RANGÉE", {"+ ROW", "+ FILA", "+ FILEIRA"}},
    {"★ MES FAVORIS", {"★ MY FAVOURITES", "★ MIS FAVORITOS", "★ MEUS FAVORITOS"}},
    {"FIN EN FONDU", {"FADE OUT", "FINAL CON FUNDIDO", "FIM EM FADE"}},
    {"✕  RETOUR", {"✕  BACK", "✕  VOLVER", "✕  VOLTAR"}},
    {"RANGÉE", {"ROW", "FILA", "FILEIRA"}},
    {"LOUANGE", {"PRAISE", "ALABANZA", "LOUVOR"}},
    {"ADORATION", {"WORSHIP", "ADORACIÓN", "ADORAÇÃO"}},
    {"FAVORIS", {"FAVOURITES", "FAVORITOS", "FAVORITOS"}},
    {"Mon set live", {"My live set", "Mi set en vivo", "Meu set ao vivo"}},
    {"Nom :", {"Name:", "Nombre:", "Nome:"}},
    {"Aucune loop préférée", {"No favourite loops", "Ningún loop favorito", "Nenhum loop favorito"}},
    {"Mettez une étoile ★ sur vos loops dans la bibliothèque, puis recommencez.", {"Put a star ★ on your loops in the library, then try again.", "Pon una estrella ★ en tus loops en la biblioteca y vuelve a intentarlo.", "Coloque uma estrela ★ nos seus loops na biblioteca e tente de novo."}},
    {"Cliquez sur une case pour lancer une loop", {"Click a pad to launch a loop", "Haz clic en una casilla para lanzar un loop", "Clique numa casa para lançar um loop"}},
    {"CALÉ SUR L'HÔTE", {"SYNCED TO HOST", "SINCRONIZADO CON EL HOST", "SINCRONIZADO COM O HOST"}},
    {"Glissez une loop ici", {"Drag a loop here", "Arrastra un loop aquí", "Arraste um loop aqui"}},
    {"À LA MESURE…", {"NEXT BAR…", "AL COMPÁS…", "NO COMPASSO…"}},
    {"FICHIER ABSENT", {"FILE MISSING", "ARCHIVO AUSENTE", "ARQUIVO AUSENTE"}},
    {"Molette : autres rangées", {"Mouse wheel: more rows", "Rueda: más filas", "Roda do mouse: mais fileiras"}},
    {"Clic : la loop part à la prochaine mesure, calée sur le tempo. Clic droit : options. Glissez des loops depuis la bibliothèque.", {"Click: the loop starts on the next bar, in time. Right-click: options. Drag loops from the library.", "Clic: el loop arranca en el siguiente compás, a tempo. Clic derecho: opciones. Arrastra loops desde la biblioteca.", "Clique: o loop começa no próximo compasso, no tempo. Botão direito: opções. Arraste loops da biblioteca."}},
    {"Renommer la rangée", {"Rename row", "Renombrar la fila", "Renomear a fileira"}},
    {"Mettre ici la loop en cours", {"Put the current loop here", "Poner aquí el loop actual", "Colocar aqui o loop atual"}},
    {"Vider la case", {"Clear pad", "Vaciar la casilla", "Esvaziar a casa"}},
    {"+ LOOP", {"+ LOOP", "+ LOOP", "+ LOOP"}},
    {"Vider la tranche", {"Clear track", "Vaciar la pista", "Esvaziar a faixa"}},
    {"Clic : la loop part avec les autres, calée sur le temps. Re-clic : elle s'arrête. Clic droit : options.", {"Click: the loop plays with the others, in time. Click again: it stops. Right-click: options.", "Clic: el loop suena con los demás, a tempo. Otro clic: se detiene. Clic derecho: opciones.", "Clique: o loop toca com os outros, no tempo. Outro clique: ele para. Botão direito: opções."}},
    {"Glissez une loop ici depuis la bibliothèque. Clic sur le nom : cette tranche reçoit la loop cliquée. Clic droit : vider. Attrapez le numéro pour déposer la loop dans votre logiciel.", {"Drag a loop here from the library. Click the name: this track receives the clicked loop. Right-click: clear. Grab the number to drop the loop into your DAW.", "Arrastre un loop aquí desde la biblioteca. Clic en el nombre: esta pista recibe el loop pulsado. Clic derecho: vaciar. Arrastre el número para soltar el loop en su DAW.", "Arraste um loop aqui da biblioteca. Clique no nome: esta faixa recebe o loop clicado. Botão direito: esvaziar. Pegue o número para soltar o loop na sua DAW."}},
    {"Monter", {"Move up", "Subir", "Subir"}},
    {"Descendre", {"Move down", "Bajar", "Descer"}},
    {"Supprimer la rangée", {"Delete row", "Eliminar la fila", "Excluir a fileira"}},
    {"MES SETS LIVE", {"MY LIVE SETS", "MIS SETS EN VIVO", "MEUS SETS AO VIVO"}},
    {"Nouveau set…", {"New set…", "Nuevo set…", "Novo set…"}},
    {"Renommer ce set…", {"Rename this set…", "Renombrar este set…", "Renomear este set…"}},
    {"Supprimer ce set", {"Delete this set", "Eliminar este set", "Excluir este set"}},
    {"Nouveau set", {"New set", "Nuevo set", "Novo set"}},
    {"Culte du dimanche", {"Sunday service", "Culto del domingo", "Culto de domingo"}},
    {"Renommer ce set", {"Rename this set", "Renombrar este set", "Renomear este set"}},
    {"Le mode live : vos loops en rangées, un clic et elles partent à la mesure suivante", {"Live mode: your loops in rows, one click and they start on the next bar", "Modo en vivo: tus loops en filas, un clic y arrancan en el siguiente compás", "Modo ao vivo: seus loops em fileiras, um clique e começam no próximo compasso"}},
    {"Ajouter une rangée avec vos loops préférées (étoile ★ dans la bibliothèque)", {"Add a row with your favourite loops (star ★ in the library)", "Añadir una fila con tus loops favoritos (estrella ★ en la biblioteca)", "Adicionar uma fileira com seus loops favoritos (estrela ★ na biblioteca)"}},
    {"Arrêt (en fondu si FADE est allumé)", {"Stop (fades out if FADE is on)", "Parar (con fundido si FADE está encendido)", "Parar (com fade se FADE estiver aceso)"}},
    {"✎ REMPLIR", {"✎ FILL", "✎ LLENAR", "✎ PREENCHER"}},
    {"Remplir le set : la bibliothèque reste visible au-dessus, glissez les loops dans les cases", {"Fill the set: the library stays visible above, drag loops into the pads", "Llenar el set: la biblioteca queda visible arriba, arrastra los loops a las casillas", "Preencher o set: a biblioteca fica visível acima, arraste os loops para as casas"}},
    {"Glissez les loops de la bibliothèque (au-dessus) dans les cases.", {"Drag loops from the library (above) into the pads.", "Arrastra los loops de la biblioteca (arriba) a las casillas.", "Arraste os loops da biblioteca (acima) para as casas."}},
    {"MESURE", {"BAR", "COMPÁS", "COMPASSO"}},
    {"TEMPS", {"BEAT", "TIEMPO", "TEMPO"}},
    {"DIRECT", {"NOW", "DIRECTO", "DIRETO"}},
    {"PASSAGE", {"SWITCH", "CAMBIO", "TROCA"}},
    {"Quand vous choisissez une autre loop pendant la lecture, l'ancienne s'efface pendant que la nouvelle monte, au moment choisi dans PASSAGE.", {"When you pick another loop during playback, the old one fades out while the new one fades in, at the moment chosen in SWITCH.", "Cuando eliges otro loop durante la reproducción, el anterior se desvanece mientras sube el nuevo, en el momento elegido en CAMBIO.", "Quando você escolhe outro loop durante a reprodução, o antigo some enquanto o novo entra, no momento escolhido em TROCA."}},
    {"Clic : la loop part au moment choisi (PASSAGE : mesure, temps ou direct), calée sur le tempo. Clic droit : options.", {"Click: the loop starts at the chosen moment (SWITCH: bar, beat or now), in time. Right-click: options.", "Clic: el loop arranca en el momento elegido (CAMBIO: compás, tiempo o directo), a tempo. Clic derecho: opciones.", "Clique: o loop começa no momento escolhido (TROCA: compasso, tempo ou direto), no tempo. Botão direito: opções."}},
    {"Enregistrer ce que joue le plugin (calé sur les mesures). Glissez ce bouton vers votre logiciel pour déposer le dernier enregistrement", {"Record what the plugin plays (in time with the bars). Drag this button into your DAW to drop the last recording", "Grabar lo que suena el plugin (a compás). Arrastra este botón a tu DAW para soltar la última grabación", "Gravar o que o plugin toca (no compasso). Arraste este botão para o seu DAW para soltar a última gravação"}},
    {"LOOPS", {"LOOPS", "LOOPS", "LOOPS"}},
    {"Couper le décompte des baguettes au début des beats", {"Cut the stick count-in at the start of beats", "Cortar la cuenta de baquetas al inicio de los beats", "Cortar a contagem das baquetas no início dos beats"}},
    {"Allumé : chaque loop joue à son propre tempo, aussi à l'enregistrement et à l'export (Ableton suit en direct par Link)", {"On: each loop plays at its own tempo, also when recording and exporting (Ableton follows live through Link)", "Encendido: cada loop suena a su propio tempo, también al grabar y exportar (Ableton sigue en directo por Link)", "Aceso: cada loop toca no seu próprio andamento, também na gravação e na exportação (o Ableton segue ao vivo pelo Link)"}},
    {"✕  FERMER", {"✕  CLOSE", "✕  CERRAR", "✕  FECHAR"}},
    {"↶  ANNULER", {"↶  UNDO", "↶  DESHACER", "↶  DESFAZER"}},
    {"CALER SUR LE TEMPS", {"SNAP TO THE BEAT", "AJUSTAR AL TIEMPO", "AJUSTAR AO TEMPO"}},
    {"▶  ÉCOUTER", {"▶  LISTEN", "▶  ESCUCHAR", "▶  OUVIR"}},
    {"AVANT", {"BEFORE", "ANTES", "ANTES"}},
    {"COUPER LE DÉCOMPTE", {"CUT THE COUNT-IN", "CORTAR LA CUENTA", "CORTAR A CONTAGEM"}},
    {"ANTI-CLIC", {"ANTI-CLICK", "ANTI-CLIC", "ANTI-CLIQUE"}},
    {"ENREGISTRER UNE COPIE", {"SAVE A COPY", "GUARDAR UNA COPIA", "SALVAR UMA CÓPIA"}},
    {"✓  ENREGISTRER DANS LA LOOP", {"✓  SAVE INTO THE LOOP", "✓  GUARDAR EN EL LOOP", "✓  SALVAR NO LOOP"}},
    {"TOUT", {"ALL", "TODO", "TUDO"}},
    {"à caler", {"to fix", "a ajustar", "a ajustar"}},
    {"Calage proposé. Vérifiez à l'écoute, ajustez si besoin, puis enregistrez.", {"Suggested alignment. Check by ear, adjust if needed, then save.", "Ajuste propuesto. Compruébalo escuchando, ajusta si hace falta y guarda.", "Ajuste proposto. Confira ouvindo, ajuste se precisar e salve."}},
    {"MODIFIER UNE LOOP", {"EDIT A LOOP", "EDITAR UN LOOP", "EDITAR UM LOOP"}},
    {"Caler une loop sur le temps : début, tempo, longueur.", {"Put a loop on the beat: start, tempo, length.", "Ajustar un loop al tiempo: inicio, tempo, duración.", "Ajustar um loop ao tempo: início, andamento, duração."}},
    {"TEMPO", {"TEMPO", "TEMPO", "ANDAMENTO"}},
    {"LONGUEUR", {"LENGTH", "DURACIÓN", "DURAÇÃO"}},
    {"mesures", {"bars", "compases", "compassos"}},
    {"Choisissez une loop dans la liste", {"Pick a loop in the list", "Elige un loop en la lista", "Escolha um loop na lista"}},
    {"DÉBUT", {"START", "INICIO", "INÍCIO"}},
    {"FIN", {"END", "FIN", "FIM"}},
    {"CALAGE AUTOMATIQUE", {"AUTOMATIC ALIGNMENT", "AJUSTE AUTOMÁTICO", "AJUSTE AUTOMÁTICO"}},
    {"DÉBUT (MS)", {"START (MS)", "INICIO (MS)", "INÍCIO (MS)"}},
    {"ÉCOUTE", {"LISTEN", "ESCUCHA", "ESCUTA"}},
    {"NETTOYAGE", {"CLEAN-UP", "LIMPIEZA", "LIMPEZA"}},
    {"Impossible de garder une copie de l'original : rien n'a été modifié.", {"Could not keep a copy of the original: nothing was changed.", "No se pudo guardar una copia del original: no se cambió nada.", "Não foi possível guardar uma cópia do original: nada foi alterado."}},
    {"Impossible d'écrire la loop (droits refusés).", {"Could not write the loop (permission denied).", "No se pudo escribir el loop (permiso denegado).", "Não foi possível gravar o loop (permissão negada)."}},
    {"Copie calée enregistrée à côté de la loop.", {"Aligned copy saved next to the loop.", "Copia ajustada guardada junto al loop.", "Cópia ajustada salva ao lado do loop."}},
    {"Loop calée et enregistrée. L'original est dans Documents / African Loops / Originaux.", {"Loop aligned and saved. The original is in Documents / African Loops / Originaux.", "Loop ajustado y guardado. El original está en Documentos / African Loops / Originaux.", "Loop ajustado e salvo. O original está em Documentos / African Loops / Originaux."}},
    {"PARAMÈTRES", {"SETTINGS", "AJUSTES", "CONFIGURAÇÕES"}},
    {"GÉNÉRAL", {"GENERAL", "GENERAL", "GERAL"}},
    {"LECTURE & TEMPO", {"PLAYBACK & TEMPO", "REPRODUCCIÓN Y TEMPO", "REPRODUÇÃO E ANDAMENTO"}},
    {"BIBLIOTHÈQUE", {"LIBRARY", "BIBLIOTECA", "BIBLIOTECA"}},
    {"ABLETON / DAW", {"ABLETON / DAW", "ABLETON / DAW", "ABLETON / DAW"}},
    {"ENREGISTREMENT", {"RECORDING", "GRABACIÓN", "GRAVAÇÃO"}},
    {"LICENCE", {"LICENCE", "LICENCIA", "LICENÇA"}},
    {"Langue", {"Language", "Idioma", "Idioma"}},
    {"Langue de tout le logiciel (aussi dans le plugin).", {"Language of the whole software (plugin included).", "Idioma de todo el software (plugin incluido).", "Idioma de todo o software (plugin incluído)."}},
    {"Tempo de chaque loop (ORIGINAL)", {"Each loop's own tempo (ORIGINAL)", "Tempo de cada loop (ORIGINAL)", "Andamento de cada loop (ORIGINAL)"}},
    {"Chaque loop joue à son propre BPM, aussi à l'enregistrement et à l'export. Éteint : le tempo du projet.", {"Each loop plays at its own BPM, also when recording and exporting. Off: the project tempo.", "Cada loop suena a su propio BPM, también al grabar y exportar. Apagado: el tempo del proyecto.", "Cada loop toca no seu BPM, também na gravação e exportação. Desligado: o andamento do projeto."}},
    {"Passage d'une loop à l'autre", {"Switching between loops", "Cambio de un loop a otro", "Troca de um loop para outro"}},
    {"Moment où la nouvelle loop entre pendant la lecture.", {"When the new loop comes in during playback.", "Momento en que entra el nuevo loop durante la reproducción.", "Momento em que o novo loop entra durante a reprodução."}},
    {"Fondu enchaîné", {"Crossfade", "Fundido cruzado", "Crossfade"}},
    {"L'ancienne loop s'efface pendant que la nouvelle monte.", {"The old loop fades out while the new one fades in.", "El loop anterior se desvanece mientras sube el nuevo.", "O loop antigo some enquanto o novo entra."}},
    {"Couper le décompte aux baguettes", {"Cut the stick count-in", "Cortar la cuenta de baquetas", "Cortar a contagem das baquetas"}},
    {"« Tac, tac, tac, tac » au début des beats : la loop commence sur le vrai premier temps.", {"“Tick, tick, tick, tick” at the start of beats: the loop starts on the real downbeat.", "«Tac, tac, tac, tac» al inicio de los beats: el loop empieza en el verdadero primer tiempo.", "«Tac, tac, tac, tac» no início dos beats: o loop começa no verdadeiro primeiro tempo."}},
    {"Métronome", {"Metronome", "Metrónomo", "Metrônomo"}},
    {"Clic sur les temps, accent sur le premier.", {"Click on the beats, accent on the first.", "Clic en los tiempos, acento en el primero.", "Clique nos tempos, acento no primeiro."}},
    {"Dossier des loops", {"Loops folder", "Carpeta de loops", "Pasta dos loops"}},
    {"Toutes les loops du dossier sont analysées et rangées par style.", {"All loops in the folder are analysed and sorted by style.", "Todos los loops de la carpeta se analizan y se ordenan por estilo.", "Todos os loops da pasta são analisados e organizados por estilo."}},
    {"CHANGER", {"CHANGE", "CAMBIAR", "MUDAR"}},
    {"Analyser à nouveau", {"Analyse again", "Analizar de nuevo", "Analisar de novo"}},
    {"Relit tout le dossier : tempo, percussions, styles. Les styles choisis à la main sont gardés.", {"Re-reads the whole folder: tempo, drums, styles. Styles chosen by hand are kept.", "Vuelve a leer toda la carpeta: tempo, percusiones, estilos. Se conservan los estilos elegidos a mano.", "Relê toda a pasta: andamento, percussões, estilos. Os estilos escolhidos à mão são mantidos."}},
    {"ANALYSER", {"ANALYSE", "ANALIZAR", "ANALISAR"}},
    {"Même tempo et mêmes mesures que les autres logiciels Link.", {"Same tempo and bars as the other Link apps.", "Mismo tempo y compases que las demás apps Link.", "Mesmo andamento e compassos que os outros apps Link."}},
    {"Enregistrer les changements de loop", {"Record loop changes", "Grabar los cambios de loop", "Gravar as trocas de loop"}},
    {"Ableton : bouton Automation Arm allumé, puis enregistrement. Logic : automation en Latch ou Touch. Chaque loop revient à sa place.", {"Ableton: Automation Arm on, then record. Logic: automation in Latch or Touch. Each loop comes back in place.", "Ableton: Automation Arm encendido y luego grabar. Logic: automatización en Latch o Touch. Cada loop vuelve a su sitio.", "Ableton: Automation Arm ligado e depois gravar. Logic: automação em Latch ou Touch. Cada loop volta ao seu lugar."}},
    {"Barre d'espace", {"Space bar", "Barra espaciadora", "Barra de espaço"}},
    {"Dans Ableton, elle reste à Ableton (Play / Stop) : le plugin suit.", {"In Ableton it stays with Ableton (Play / Stop): the plugin follows.", "En Ableton se queda en Ableton (Play / Stop): el plugin sigue.", "No Ableton ela fica com o Ableton (Play / Stop): o plugin segue."}},
    {"Dossier des enregistrements (● REC)", {"Recordings folder (● REC)", "Carpeta de grabaciones (● REC)", "Pasta das gravações (● REC)"}},
    {"OUVRIR", {"OPEN", "ABRIR", "ABRIR"}},
    {"Originaux des loops modifiées", {"Originals of edited loops", "Originales de los loops editados", "Originais dos loops editados"}},
    {"Code de cet ordinateur et activation.", {"This computer's code and activation.", "Código de este ordenador y activación.", "Código deste computador e ativação."}},
    {"VOIR", {"VIEW", "VER", "VER"}},
    {"Activée sur cet ordinateur.", {"Activated on this computer.", "Activada en este ordenador.", "Ativada neste computador."}},
    {"Démo : ", {"Demo: ", "Demo: ", "Demo: "}},
    {"Pas encore activée.", {"Not activated yet.", "Aún no activada.", "Ainda não ativada."}},
    {"Fichier introuvable : la bibliothèque va être relue.", {"File not found: the library will be re-read.", "Archivo no encontrado: la biblioteca se volverá a leer.", "Arquivo não encontrado: a biblioteca será relida."}},
    {"Analyse de la loop…", {"Analysing the loop…", "Analizando el loop…", "Analisando o loop…"}},
    {"Calée : premier temps trouvé, tempo et longueur mesurés.", {"Aligned: first beat found, tempo and length measured.", "Ajustado: primer tiempo encontrado, tempo y duración medidos.", "Ajustado: primeiro tempo encontrado, andamento e duração medidos."}},
    {"Coups sur la grille :", {"Hits on the grid:", "Golpes en la rejilla:", "Batidas na grade:"}},
    {"Écoutez, puis enregistrez.", {"Listen, then save.", "Escucha y guarda.", "Ouça e salve."}},
    {"Loop libre ou irrégulière : vérifiez à l'écoute.", {"Free or irregular loop: check by ear.", "Loop libre o irregular: compruébalo escuchando.", "Loop livre ou irregular: confira ouvindo."}},
    {"Décompte aux baguettes retiré.", {"Stick count-in removed.", "Conteo de baquetas quitado.", "Contagem das baquetas removida."}},
    {"Calage en cours…", {"Aligning…", "Ajustando…", "Ajustando…"}},
    {"Analyse…", {"Analysing…", "Analizando…", "Analisando…"}},
    {"grille", {"grid", "rejilla", "grade"}},
};

using Table = std::unordered_map<juce::String, const Row*>;

const Table& table() {
    static const Table t = [] {
        Table m;
        for (const auto& r : kRows) m[juce::String::fromUTF8(r.fr)] = &r;
        return m;
    }();
    return t;
}

juce::File settingsFile() {
    return africanloops::appFolder()
        .getChildFile("langue.txt");
}

Id fromCode(const juce::String& code) {
    const auto c = code.trim().toLowerCase().substring(0, 2);
    if (c == "fr") return Fr;
    if (c == "es") return Es;
    if (c == "pt") return Pt;
    if (c == "en") return En;
    return Count;
}

const char* code(Id l) {
    switch (l) {
        case En: return "en";
        case Es: return "es";
        case Pt: return "pt";
        case Fr:
        case Count: break;
    }
    return "fr";
}

std::atomic<int>& state() {
    static std::atomic<int> s{[] {
        // choix déjà fait sur cet ordinateur, sinon la langue du système
        auto l = fromCode(settingsFile().loadFileAsString());
        // sinon la langue choisie dans l'installateur (dossier commun à tous les utilisateurs)
        if (l == Count)
            l = fromCode(juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory)
                             .getChildFile("JB Praise/African Loops/langue.txt").loadFileAsString());
        if (l == Count) l = fromCode(juce::SystemStats::getUserLanguage());
        if (l == Count) l = En;
        return (int)l;
    }()};
    return s;
}

}  // namespace

Id current() { return (Id)state().load(); }

void set(Id l) {
    if (l < 0 || l >= Count || l == current()) return;
    state() = (int)l;
    auto f = settingsFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(code(l));
}

juce::String nativeName(Id l) {
    switch (l) {
        case Fr: return juce::String::fromUTF8("Français");
        case En: return "English";
        case Es: return juce::String::fromUTF8("Español");
        case Pt: return juce::String::fromUTF8("Português");
        case Count: break;
    }
    return {};
}

juce::String tr(const juce::String& french) {
    const auto l = current();
    if (l == Fr || french.isEmpty()) return french;
    const auto& t = table();
    auto it = t.find(french);
    if (it == t.end()) return french;
    return juce::String::fromUTF8(it->second->other[l - 1]);
}

int tableSize() { return (int)(sizeof(kRows) / sizeof(kRows[0])); }

juce::StringArray missing() {
    juce::StringArray out;
    for (const auto& r : kRows)
        for (auto* o : r.other)
            if (o == nullptr || *o == 0) out.add(juce::String::fromUTF8(r.fr));
    return out;
}

}  // namespace lang
