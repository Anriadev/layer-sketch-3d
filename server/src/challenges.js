// Temas del reto semanal. Cambian cada lunes (UTC) y se repiten en ciclo.
// Orden de cada tema: es, en, fr, de, it, pt, nl, ru, ja, zh, tw, ko
const LANGS = ["es", "en", "fr", "de", "it", "pt", "nl", "ru", "ja", "zh", "tw", "ko"];
const THEMES = [
  ["Tu mascota", "Your pet", "Ton animal", "Dein Haustier", "Il tuo animale", "Seu bichinho", "Je huisdier", "Ваш питомец", "ペット", "你的宠物", "你的寵物", "내 반려동물"],
  ["El espacio", "Outer space", "L'espace", "Der Weltraum", "Lo spazio", "O espaço", "De ruimte", "Космос", "宇宙", "太空", "太空", "우주"],
  ["Bajo el mar", "Under the sea", "Sous la mer", "Unter dem Meer", "Sotto il mare", "No fundo do mar", "Onder de zee", "Под водой", "海の中", "海底世界", "海底世界", "바닷속"],
  ["Tu comida favorita", "Your favorite food", "Ton plat préféré", "Dein Lieblingsessen", "Il tuo cibo preferito", "Sua comida favorita", "Je lievelingseten", "Любимая еда", "好きな食べもの", "最爱的食物", "最愛的食物", "좋아하는 음식"],
  ["Un monstruo amigable", "A friendly monster", "Un gentil monstre", "Ein freundliches Monster", "Un mostro simpatico", "Um monstro amigável", "Een vriendelijk monster", "Добрый монстр", "やさしいモンスター", "友善的怪兽", "友善的怪獸", "착한 괴물"],
  ["Tu ciudad", "Your city", "Ta ville", "Deine Stadt", "La tua città", "Sua cidade", "Je stad", "Ваш город", "あなたの街", "你的城市", "你的城市", "우리 동네"],
  ["Dinosaurios", "Dinosaurs", "Dinosaures", "Dinosaurier", "Dinosauri", "Dinossauros", "Dinosaurussen", "Динозавры", "恐竜", "恐龙", "恐龍", "공룡"],
  ["Un robot", "A robot", "Un robot", "Ein Roboter", "Un robot", "Um robô", "Een robot", "Робот", "ロボット", "机器人", "機器人", "로봇"],
  ["El bosque", "The forest", "La forêt", "Der Wald", "Il bosco", "A floresta", "Het bos", "Лес", "森", "森林", "森林", "숲"],
  ["Tu videojuego favorito", "Your favorite video game", "Ton jeu vidéo préféré", "Dein Lieblingsvideospiel", "Il tuo videogioco preferito", "Seu videogame favorito", "Je favoriete videogame", "Любимая видеоигра", "好きなゲーム", "最爱的游戏", "最愛的遊戲", "좋아하는 게임"],
  ["Un castillo", "A castle", "Un château", "Eine Burg", "Un castello", "Um castelo", "Een kasteel", "Замок", "お城", "城堡", "城堡", "성"],
  ["Lluvia", "Rain", "La pluie", "Regen", "Pioggia", "Chuva", "Regen", "Дождь", "雨", "下雨", "下雨", "비"],
  ["Autorretrato", "Self-portrait", "Autoportrait", "Selbstporträt", "Autoritratto", "Autorretrato", "Zelfportret", "Автопортрет", "自画像", "自画像", "自畫像", "자화상"],
  ["Volar", "Flying", "Voler", "Fliegen", "Volare", "Voar", "Vliegen", "Полёт", "空を飛ぶ", "飞翔", "飛翔", "하늘을 날다"],
  ["Un dragón", "A dragon", "Un dragon", "Ein Drache", "Un drago", "Um dragão", "Een draak", "Дракон", "ドラゴン", "龙", "龍", "드래곤"],
  ["Música", "Music", "La musique", "Musik", "Musica", "Música", "Muziek", "Музыка", "音楽", "音乐", "音樂", "음악"],
  ["De noche", "At night", "La nuit", "In der Nacht", "Di notte", "À noite", "'s Nachts", "Ночью", "夜", "夜晚", "夜晚", "밤"],
  ["Un viaje en tren", "A train ride", "Un voyage en train", "Eine Zugfahrt", "Un viaggio in treno", "Uma viagem de trem", "Een treinreis", "Поездка на поезде", "電車の旅", "火车旅行", "火車旅行", "기차 여행"],
  ["Flores", "Flowers", "Des fleurs", "Blumen", "Fiori", "Flores", "Bloemen", "Цветы", "花", "花朵", "花朵", "꽃"],
  ["Tu personaje inventado", "Your own character", "Ton propre personnage", "Deine eigene Figur", "Un tuo personaggio", "Seu próprio personagem", "Je eigen personage", "Ваш персонаж", "オリジナルキャラ", "原创角色", "原創角色", "나만의 캐릭터"],
  ["La playa", "The beach", "La plage", "Der Strand", "La spiaggia", "A praia", "Het strand", "Пляж", "ビーチ", "海滩", "海灘", "해변"],
  ["Algo que da miedo", "Something spooky", "Quelque chose qui fait peur", "Etwas Gruseliges", "Qualcosa di spaventoso", "Algo assustador", "Iets engs", "Что-то страшное", "こわいもの", "吓人的东西", "嚇人的東西", "무서운 것"],
  ["Montañas", "Mountains", "Les montagnes", "Berge", "Montagne", "Montanhas", "Bergen", "Горы", "山", "山脉", "山脈", "산"],
  ["Tu consola", "Your console", "Ta console", "Deine Konsole", "La tua console", "Seu console", "Je console", "Ваша консоль", "あなたのゲーム機", "你的游戏机", "你的遊戲機", "내 게임기"],
];

const DAY = 86_400_000;

// Semanas desde 1970, empezando en lunes (el 1/1/1970 fue jueves)
export function currentChallenge(lang = "en", now = Date.now()) {
  const week = Math.floor((now / DAY + 3) / 7);
  const li = Math.max(0, LANGS.indexOf(lang));
  const theme = THEMES[week % THEMES.length];
  return { key: "w" + week, title: theme[li] || theme[1], ends: ((week + 1) * 7 - 3) * DAY };
}
