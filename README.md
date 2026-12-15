# Acoustic Strummer

פלגין MIDI (VST3) שהופך אקורד שמנגנים במקלדת לפריטת גיטרה אקוסטית.
הפלגין לא משמיע צליל בעצמו: הוא שולח MIDI לגיטרה וירטואלית (סמפלר) שמחוברת אחריו.

## מה הוא עושה
- מזהה את האקורד שמוחזק במקלדת ובונה ממנו צורת אקורד אמיתית של גיטרה (C = x32010, G = 320003 וכו'). התו הנמוך ביותר נחשב לבס.
- מנגן דפוס פריטה בסנכרון לטמפו של התוכנה. כשהתוכנה עצורה, השעון הפנימי מתחיל ברגע שלוחצים אקורד.
- אם האקורד נלחץ קצת אחרי הפעמה (עד 120ms), הפריטה של אותה פעמה מתנגנת בכל זאת.

## פרמטרים
| פרמטר | מה זה |
|---|---|
| Pattern | 12 דפוסים: Pop Strum, Ballad, Driving 8ths, Sixteenths, Chuck Groove, Boom-Chick, Travis Picking, Arpeggio, Waltz 3/4, 6/8 Arpeggio, Half Notes, Whole Note |
| Strum Speed | משך פריטה מלאה של 6 מיתרים (5 עד 120ms) |
| Humanize | סטיות קטנות בתזמון ובעוצמה |
| Swing | סווינג על שמיניות |
| Velocity | עוצמה בסיסית |
| Capo | קאפו 0 עד 7 |
| Voicing | Guitar Shape (צורת גיטרה) או As Played (בדיוק התווים שניגנת) |
| Latch | ממשיך לנגן את האקורד האחרון אחרי שעוזבים את המקלדת (כשהתוכנה מנגנת) |
| Output Channel | ערוץ MIDI ליציאה |

## בנייה לווינדוס
כל push ל-GitHub מריץ את `.github/workflows/build.yml`, שבונה את הפלגין על Windows.
הקובץ המוכן נמצא בלשונית Actions, בריצה האחרונה, תחת Artifacts: `AcousticStrummer-Windows-VST3`.
מחלצים את התיקייה `Acoustic Strummer.vst3` ומעתיקים אותה ל:
`C:\Program Files\Common Files\VST3\`

## הוספת דפוס משלך
ב-`Source/Patterns.h`, שורה לכל דפוס, טוקן לכל שש-עשרית:
`D`/`d` פריטה למטה (חזקה/רכה), `U`/`u` פריטה למעלה, `X` השתקה, `-` הפסקה,
`B` בס, `b` בס מתחלף, `1`-`6` מיתר בודד (1 = המיתר הדק). אפשר לשלב, למשל `B1`.
16 טוקנים = תיבה של 4/4, 12 טוקנים = 3/4 או 6/8.

## בדיקה בלי DAW
```
cmake -B build -DSTRUMMER_TESTS=ON
cmake --build build --target StrumTest
```
