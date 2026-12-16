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

## הורדה והתקנה
את הקבצים המוכנים מורידים מדף ה-Releases של המאגר (בצד ימין בעמוד הראשי), בלי צורך בחשבון GitHub.

**Windows:** מחלצים את `AcousticStrummer-Windows-VST3.zip` ומעתיקים את התיקייה `Acoustic Strummer.vst3` ל:
`C:\Program Files\Common Files\VST3\`

**Mac:** מחלצים את `AcousticStrummer-Mac-VST3-AU.zip`, ואז:
- את `Acoustic Strummer.vst3` מעתיקים ל-`~/Library/Audio/Plug-Ins/VST3/`
- את `Acoustic Strummer.component` (ל-Logic) מעתיקים ל-`~/Library/Audio/Plug-Ins/Components/`

הפלגין לא חתום אצל Apple, ולכן macOS עלול לחסום אותו. כדי לשחרר, מריצים בטרמינל:
```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Acoustic Strummer.vst3" ~/Library/Audio/Plug-Ins/Components/"Acoustic Strummer.component"
```
ב-Logic הפלגין מופיע תחת MIDI FX. בשאר התוכנות הוא נטען ככלי (Instrument) שמוציא MIDI.

**Linux:** מחלצים את `AcousticStrummer-Linux-VST3.zip` ומעתיקים את `Acoustic Strummer.vst3` ל-`~/.vst3/`

## חיבור ב-Cubase
1. טוענים את הגיטרה הווירטואלית (הסמפלר) על Instrument Track רגיל.
2. מוסיפים Instrument Track נוסף ובוחרים בו את **Acoustic Strummer** (נמצא תחת Instrument / Generator). הוא לא משמיע צליל בעצמו.
3. בטראק של הגיטרה, ב-Inspector, משנים את **MIDI Input** ל-`Acoustic Strummer - MIDI Out` (בחלק מהגרסאות: `Event Output`).
4. מדליקים בטראק של הגיטרה את כפתור **Monitor**.
5. בוחרים (Record Enable) את הטראק של Acoustic Strummer ומנגנים אקורדים במקלדת.

כדי להקליט את הפריטה עצמה כתווים, מקליטים בטראק של הגיטרה. כדי להקליט רק את האקורדים ולשנות דפוס אחר כך, מקליטים בטראק של Acoustic Strummer.

## בנייה אוטומטית
כל push ל-GitHub מריץ את `.github/workflows/build.yml`, שבונה את הפלגין לווינדוס, למק וללינוקס.
כל בנייה מוצלחת מעדכנת את הגרסה בדף ה-Releases לפי מספר הגרסה שב-CMakeLists.txt. כדי לפתוח גרסה חדשה, מעלים את המספר שם.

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
