"""Made-up stories for the screenshots (tech, sports and science), each in
English and Arabic. Everything here is invented: the places, people and events.
scripts/demo-content.py turns them into feeds and article pages."""

SOURCES = {
    "tech": {"en": ("Circuit Notes", "circuit-notes"), "ar": ("نشرة الدوائر", "dawaer")},
    "sports": {"en": ("Final Whistle", "final-whistle"), "ar": ("صافرة النهاية", "safira")},
    "science": {"en": ("Field & Lab", "field-and-lab"), "ar": ("مختبر وحقل", "mukhtabar")},
}

# Each story: id, source, date, picture, optional pictures inside the text
# (after which paragraph), then the text in each language.
STORIES = [
    {
        "id": "window-light-reader", "source": "tech", "date": "Thu, 24 Dec 2026 08:10:00 GMT",
        "img": "reader-sun",
        "en": {
            "title": "An e-reader that charges on window light",
            "summary": "A student team built a reader that runs for a month on the light from an ordinary window.",
            "body": [
                "A team of engineering students in Westhaven has built an e-reader that never needs a cable. A strip of solar cells along its top edge charges a small battery from the light of an ordinary window, and the team says a few hours by the window each week keep it running.",
                "The trick is not the solar cells, which are the same kind found in garden lamps, but how little the reader asks of them. An e-ink screen uses power only when the page changes. Between pages it holds the text for free, so a reader that turns a page every minute spends almost all of its time doing nothing at all.",
                "\"We measured everything,\" said Mara Lindqvist, who led the project. \"The radio was the worst. Checking for new books every hour used more power than reading. Now it only connects when you ask it to, and the battery lasts a month even in December.\"",
                "The prototype is thicker than a shop-bought reader and the case is printed plastic, but the team has published the drawings and the parts list so that others can build their own. Two schools have already asked for a small batch for their libraries.",
                "Next year the students want to try a screen with a warm front light that switches itself off when the room is bright enough. \"Light you do not need is light you have to store,\" Lindqvist said.",
            ],
        },
        "ar": {
            "title": "قارئ إلكتروني يشحن من ضوء النافذة",
            "summary": "فريق من الطلاب صنع قارئاً يعمل شهراً كاملاً على ضوء نافذة عادية.",
            "body": [
                "صنع فريق من طلاب الهندسة في مدينة وستهيفن قارئاً إلكترونياً لا يحتاج إلى كابل أبداً. شريط من الخلايا الشمسية على حافته العليا يشحن بطارية صغيرة من ضوء نافذة عادية، ويقول الفريق إن بضع ساعات بجانب النافذة كل أسبوع تكفي لتشغيله.",
                "السر ليس في الخلايا الشمسية، فهي من النوع نفسه المستخدم في مصابيح الحدائق، بل في قلة ما يطلبه القارئ منها. شاشة الحبر الإلكتروني لا تستهلك الطاقة إلا عند تغيير الصفحة، وبين الصفحات تحتفظ بالنص دون أي استهلاك، فيقضي القارئ معظم وقته دون أن يفعل شيئاً.",
                "قالت مارا ليندكفيست التي قادت المشروع: «قسنا كل شيء. كان الاتصال اللاسلكي أسوأ ما في الجهاز، فالبحث عن كتب جديدة كل ساعة كان يستهلك طاقة أكثر من القراءة نفسها. الآن لا يتصل إلا حين تطلب ذلك، وتدوم البطارية شهراً حتى في ديسمبر».",
                "النموذج الأولي أسمك من القارئات المتاحة في المتاجر، وغلافه من البلاستيك المطبوع، لكن الفريق نشر الرسومات وقائمة القطع ليتمكن غيرهم من صنع أجهزتهم. وقد طلبت مدرستان دفعة صغيرة لمكتبتيهما.",
                "يريد الطلاب في العام المقبل تجربة شاشة بإضاءة أمامية دافئة تنطفئ وحدها حين تكون الغرفة مضيئة بما يكفي. تقول ليندكفيست: «الضوء الذي لا تحتاجه ضوء عليك أن تخزّنه».",
            ],
        },
    },
    {
        "id": "open-traffic-lights", "source": "tech", "date": "Tue, 22 Dec 2026 13:40:00 GMT",
        "img": "crossroads",
        "en": {
            "title": "Millbrook publishes the code behind its traffic lights",
            "summary": "The town's crossings now run on software anyone can read, and residents are already suggesting changes.",
            "body": [
                "The small town of Millbrook has put the software that runs its eleven traffic lights online for anyone to read. The council says it is the first time residents can see exactly why a light stays red, and suggest a better rule if they find one.",
                "The old controllers were twenty years old and ran on fixed timers. The new ones count waiting cars and people at each crossing and change the lights when the queue on one side grows longer than the other. The rules fit on a single page.",
                "Within a week of publishing, a retired bus driver noticed that the crossing near the primary school gave pedestrians only nine seconds in the afternoon. The council tested his suggestion of fourteen seconds on a Saturday and kept it.",
                "\"People trust what they can check,\" said Tomas Reyes, the engineer who wrote most of the code. \"Nobody has to take our word for it any more. If a light seems unfair, you can look up the rule and tell us what is wrong with it.\"",
                "Changes still go through the council's road team before they reach a real crossing, and every change is tried on a computer model of the town first. Two nearby towns have asked to use the same software.",
            ],
        },
        "ar": {
            "title": "بلدة ميلبروك تنشر برنامج إشارات المرور للجميع",
            "summary": "أصبحت تقاطعات البلدة تعمل ببرنامج يستطيع أي شخص قراءته، والسكان بدأوا يقترحون تعديلات.",
            "body": [
                "نشرت بلدة ميلبروك الصغيرة البرنامج الذي يدير إشارات المرور الإحدى عشرة فيها على الإنترنت ليقرأه الجميع. ويقول المجلس البلدي إنها المرة الأولى التي يستطيع فيها السكان معرفة سبب بقاء الإشارة حمراء، واقتراح قاعدة أفضل إن وجدوها.",
                "كانت أجهزة التحكم القديمة تعمل منذ عشرين عاماً بمؤقتات ثابتة. أما الجديدة فتعدّ السيارات والمشاة المنتظرين عند كل تقاطع، وتغيّر الإشارة حين يطول الطابور في جهة أكثر من الأخرى. والقواعد كلها تتسع لصفحة واحدة.",
                "بعد أسبوع من النشر، لاحظ سائق حافلة متقاعد أن معبر المشاة قرب المدرسة الابتدائية لا يمنح المشاة سوى تسع ثوانٍ بعد الظهر. جرّب المجلس اقتراحه بأربع عشرة ثانية يوم سبت، ثم اعتمده.",
                "قال توماس رييس، المهندس الذي كتب معظم البرنامج: «الناس يثقون بما يستطيعون التحقق منه. لم يعد أحد مضطراً لتصديق كلامنا. إذا بدت لك إشارة غير عادلة فابحث عن قاعدتها وأخبرنا بما فيها من خطأ».",
                "ما زالت التعديلات تمر على فريق الطرق في المجلس قبل أن تصل إلى أي تقاطع حقيقي، وتُجرَّب كل التعديلات أولاً على نموذج حاسوبي للبلدة. وقد طلبت بلدتان مجاورتان استخدام البرنامج نفسه.",
            ],
        },
    },
    {
        "id": "battery-recycling", "source": "tech", "date": "Sat, 19 Dec 2026 10:05:00 GMT",
        "img": "battery",
        "en": {
            "title": "A cheaper way to recover metals from old phone batteries",
            "summary": "A lab process uses warm salt water instead of furnaces to take batteries apart.",
            "body": [
                "Most old phone batteries end up in a drawer, and the ones that are recycled are usually melted in large furnaces. A research group at the Northfield Institute says it can recover most of the useful metals with warm salt water and electricity instead.",
                "The batteries are first discharged and shredded. The powder goes into a tank of salty water at about sixty degrees, and a small current pulls the metals out one at a time onto separate plates. The group says the method uses about a third of the energy of a furnace.",
                "\"The furnace approach works, but it only pays off at a very large scale,\" said Dr. Anika Sorensen, who leads the group. \"A process this simple could run in a shipping container next to a collection point, in a town that will never have a big recycling plant.\"",
                "So far the tank holds only a few kilograms, and the team is still working on the cobalt, which comes out less pure than the rest. A larger tank is being built for a test with a local electronics repair shop next spring.",
                "The researchers also want to make collection easier. \"The best recycling method in the world is useless if the battery stays in the drawer,\" Sorensen said.",
            ],
        },
        "ar": {
            "title": "طريقة أرخص لاستخراج المعادن من بطاريات الهواتف القديمة",
            "summary": "عملية مخبرية تستخدم الماء المالح الدافئ بدلاً من الأفران لتفكيك البطاريات.",
            "body": [
                "ينتهي معظم بطاريات الهواتف القديمة في أدراج المنازل، وما يُعاد تدويره منها يُصهر عادة في أفران ضخمة. وتقول مجموعة بحثية في معهد نورثفيلد إنها تستطيع استخراج معظم المعادن المفيدة باستخدام الماء المالح الدافئ والكهرباء بدلاً من ذلك.",
                "تُفرَّغ البطاريات أولاً ثم تُفرم، ويوضع المسحوق في حوض من الماء المالح بحرارة ستين درجة تقريباً، فيسحب تيار صغير المعادن واحداً تلو الآخر إلى ألواح منفصلة. وتقول المجموعة إن الطريقة تستهلك نحو ثلث طاقة الفرن.",
                "قالت الدكتورة أنيكا سورنسن التي تقود المجموعة: «طريقة الأفران ناجحة، لكنها لا تكون مجدية إلا على نطاق ضخم جداً. أما عملية بهذه البساطة فيمكن تشغيلها في حاوية شحن بجانب نقطة تجميع، في بلدة لن يكون فيها مصنع تدوير كبير أبداً».",
                "حتى الآن لا يتسع الحوض إلا لبضعة كيلوغرامات، وما زال الفريق يعمل على الكوبالت الذي يخرج أقل نقاءً من غيره. ويجري بناء حوض أكبر لتجربة مع ورشة محلية لإصلاح الأجهزة في الربيع المقبل.",
                "ويريد الباحثون أيضاً تسهيل جمع البطاريات. تقول سورنسن: «أفضل طريقة تدوير في العالم لا فائدة منها إذا بقيت البطارية في الدرج».",
            ],
        },
    },
    {
        "id": "rain-marathon", "source": "sports", "date": "Wed, 23 Dec 2026 17:30:00 GMT",
        "img": "runners",
        "en": {
            "title": "A course record at the harbour marathon, in the rain",
            "summary": "Heavy rain and cold wind could not stop Ines Carvalho from breaking a twelve-year-old record.",
            "body": [
                "Ines Carvalho broke the women's course record at the Westhaven Harbour Marathon on Sunday, finishing in 2 hours 24 minutes and 51 seconds despite rain that fell from the start to the finish line.",
                "The old record had stood for twelve years. Carvalho ran most of the race alone after leaving the leading group at the eighteen-kilometre mark, where the course turns away from the sea and the wind finally drops.",
                "\"I stopped looking at my watch after half way,\" she said, still wrapped in a foil blanket. \"In the rain you cannot fight the weather, so I just tried to run each kilometre the same as the one before.\"",
                "The men's race was closer. Three runners entered the last kilometre together, and Daniel Mbeki won the sprint along the harbour wall by two seconds. More than six thousand people finished, a record for the event.",
                "The organisers had laid extra mats on the cobbled section near the old fish market after complaints last year. \"Nobody fell there today,\" the race director said. \"In this weather, that may be the result I am proudest of.\"",
            ],
        },
        "ar": {
            "title": "رقم قياسي جديد في ماراثون الميناء تحت الأمطار",
            "summary": "لم تمنع الأمطار الغزيرة والرياح الباردة إينيس كارفاليو من تحطيم رقم صمد اثني عشر عاماً.",
            "body": [
                "حطمت إينيس كارفاليو الرقم القياسي للسيدات في ماراثون ميناء وستهيفن يوم الأحد، وأنهت السباق في ساعتين و24 دقيقة و51 ثانية، رغم أمطار هطلت من خط البداية حتى خط النهاية.",
                "كان الرقم السابق صامداً منذ اثني عشر عاماً. وركضت كارفاليو معظم السباق وحدها بعد أن ابتعدت عن المجموعة المتقدمة عند الكيلومتر الثامن عشر، حيث ينعطف المسار بعيداً عن البحر وتهدأ الرياح أخيراً.",
                "قالت وهي ما تزال ملتفة ببطانية حرارية: «توقفت عن النظر إلى ساعتي بعد منتصف السباق. تحت المطر لا يمكنك أن تحارب الطقس، فحاولت فقط أن أركض كل كيلومتر كما ركضت الذي قبله».",
                "أما سباق الرجال فكان أكثر تقارباً، إذ دخل ثلاثة عدّائين الكيلومتر الأخير معاً، وفاز دانيال مبيكي بالسباق النهائي على طول سور الميناء بفارق ثانيتين. وأنهى السباق أكثر من ستة آلاف مشارك، وهو رقم قياسي للحدث.",
                "كان المنظمون قد فرشوا حصائر إضافية على الجزء المرصوف بالحجارة قرب سوق السمك القديم بعد شكاوى العام الماضي. وقال مدير السباق: «لم يسقط أحد هناك اليوم. في طقس كهذا، ربما تكون هذه هي النتيجة التي أفخر بها أكثر من غيرها».",
            ],
        },
    },
    {
        "id": "village-academy", "source": "sports", "date": "Mon, 21 Dec 2026 09:15:00 GMT",
        "img": "pitch",
        "en": {
            "title": "The village academy that keeps sending players to the national league",
            "summary": "Oakridge has one pitch and four hundred people, and seven of its players now play professionally.",
            "body": [
                "Oakridge has four hundred people, one shop and a single football pitch that floods every spring. It also has seven former youth players in the national league, more than towns a hundred times its size.",
                "The academy was started fifteen years ago by Ruth Adebayo, a primary school teacher who volunteered to coach on Wednesday evenings. Her rule was simple: every child plays every position until the age of twelve, including goalkeeper.",
                "\"Children who have been in goal understand defenders, and defenders who have played up front know what strikers want,\" Adebayo said. \"We could not afford specialists, so everybody had to understand everything.\"",
                "The academy has no scouts and no entry trials. Children from the surrounding farms are driven in by parents who take turns, and the older players coach the younger ones on Saturday mornings.",
                "This winter the village finally raised enough money to drain the pitch. \"We will miss the mud a little,\" Adebayo said. \"It taught them to pass the ball, because nobody could dribble through it.\"",
            ],
        },
        "ar": {
            "title": "أكاديمية القرية التي لا تتوقف عن إرسال لاعبين إلى الدوري الممتاز",
            "summary": "في أوكريدج ملعب واحد وأربعمئة نسمة، وسبعة من لاعبيها يلعبون الآن بشكل احترافي.",
            "body": [
                "يسكن قرية أوكريدج أربعمئة شخص، وفيها متجر واحد وملعب كرة قدم وحيد يغمره الماء كل ربيع. لكن فيها أيضاً سبعة لاعبين سابقين من فرق الناشئين يلعبون في الدوري الممتاز، أكثر من مدن يفوق حجمها حجم القرية مئة مرة.",
                "أسست الأكاديمية قبل خمسة عشر عاماً روث أديبايو، معلمة المدرسة الابتدائية التي تطوعت للتدريب مساء كل أربعاء. وكانت قاعدتها بسيطة: كل طفل يلعب في كل المراكز حتى سن الثانية عشرة، بما في ذلك حراسة المرمى.",
                "تقول أديبايو: «الأطفال الذين وقفوا في المرمى يفهمون المدافعين، والمدافعون الذين لعبوا في الهجوم يعرفون ما يريده المهاجمون. لم نكن نملك المال لمدربين متخصصين، فكان على الجميع أن يفهموا كل شيء».",
                "لا توجد في الأكاديمية لجان اكتشاف مواهب ولا اختبارات قبول. يأتي أطفال المزارع المحيطة مع آبائهم الذين يتناوبون على توصيلهم، ويدرّب اللاعبون الأكبر سناً الأصغر منهم صباح كل سبت.",
                "هذا الشتاء جمعت القرية أخيراً ما يكفي من المال لتصريف مياه الملعب. تقول أديبايو: «سنفتقد الطين قليلاً. لقد علّمهم تمرير الكرة، لأن أحداً لم يكن يستطيع المراوغة فيه».",
            ],
        },
    },
    {
        "id": "last-second-final", "source": "sports", "date": "Fri, 18 Dec 2026 21:50:00 GMT",
        "img": "hoop",
        "en": {
            "title": "Wheelchair basketball final decided in the last second",
            "summary": "Riverside Rollers won the national title with a shot from the corner as the buzzer sounded.",
            "body": [
                "The national wheelchair basketball final ended the way finals rarely do: with the ball in the air as the buzzer sounded. Sami Haddad's shot from the corner dropped through the net, and Riverside Rollers beat Eastport 61-60.",
                "Eastport had led for most of the game, using their speed to break forward after every missed Riverside shot. With two minutes left they were six points ahead and the crowd of three thousand was already on its feet.",
                "Riverside's coach changed to a tighter defence, and two quick steals brought the score back to a single point. With four seconds left, Haddad took the inbound pass, turned and shot over two defenders.",
                "\"I did not see it go in,\" Haddad said. \"I only heard the noise. We practise that shot every Tuesday, and every Tuesday I miss it more often than I make it.\"",
                "It is Riverside's first title in nine years. The club, which trains in a school sports hall, says it hopes the win will bring in new players, especially younger ones who have never tried the sport.",
            ],
        },
        "ar": {
            "title": "نهائي كرة السلة على الكراسي المتحركة يُحسم في الثانية الأخيرة",
            "summary": "فاز فريق ريفرسايد باللقب الوطني برمية من الزاوية مع صافرة النهاية.",
            "body": [
                "انتهى نهائي البطولة الوطنية لكرة السلة على الكراسي المتحركة بطريقة نادراً ما تنتهي بها النهائيات: الكرة في الهواء حين انطلقت صافرة النهاية. سقطت رمية سامي حداد من الزاوية في السلة، وفاز ريفرسايد على إيستبورت 61 مقابل 60.",
                "تقدّم إيستبورت معظم المباراة مستفيداً من سرعته في الهجوم المرتد بعد كل رمية ضائعة لريفرسايد. وقبل دقيقتين من النهاية كان متقدماً بست نقاط، وكان ثلاثة آلاف متفرج قد وقفوا على أقدامهم.",
                "غيّر مدرب ريفرسايد إلى دفاع أكثر ضغطاً، فأعادت كرتان مقطوعتان بسرعة الفارق إلى نقطة واحدة. وقبل أربع ثوانٍ من النهاية استلم حداد الكرة، واستدار ورمى فوق مدافعَين.",
                "قال حداد: «لم أرَ الكرة تدخل، سمعت الضجيج فقط. نتدرّب على هذه الرمية كل ثلاثاء، وفي كل ثلاثاء أضيّعها أكثر مما أسجلها».",
                "إنه أول لقب لريفرسايد منذ تسع سنوات. ويأمل النادي الذي يتدرب في صالة رياضية مدرسية أن يجذب الفوز لاعبين جدداً، خاصة الأصغر سناً ممن لم يجرّبوا هذه الرياضة من قبل.",
            ],
        },
    },
    {
        "id": "new-comet", "source": "science", "date": "Thu, 24 Dec 2026 06:00:00 GMT",
        "img": "comet", "inline": [(1, "telescope"), (3, "orbit")],
        "en": {
            "title": "Amateur astronomers spot a new comet before the observatories",
            "summary": "Two friends with a backyard telescope found the faint comet three nights before anyone else.",
            "body": [
                "Two amateur astronomers in the hills above Westhaven have discovered a new comet, three nights before it was picked up by the large survey telescopes. It has been named Comet Varga-Holm, after the two friends who found it.",
                "Elena Varga and Peter Holm have been photographing the same patch of sky from Varga's garden every clear night for six years. They compare each night's pictures with the last, looking for anything that has moved.",
                "\"It was a smudge, nothing more,\" Holm said. \"We almost wrote it off as a reflection. Then it was there again the next night, a little further along, and we both went very quiet.\"",
                "Astronomers have since worked out its path. The comet is coming in from far beyond the planets and will pass closest to the Sun in late March. It is unlikely to become bright enough to see without binoculars, but it should make a fine sight in a small telescope in early spring.",
                "The discovery has already been confirmed by three observatories. \"Big telescopes look at a great deal of sky very quickly,\" said Varga. \"We look at a small piece of sky very patiently. There is room for both.\"",
            ],
        },
        "ar": {
            "title": "فلكيان هاويان يرصدان مذنباً جديداً قبل المراصد",
            "summary": "اكتشف صديقان بتلسكوب في حديقة المنزل المذنب الخافت قبل أي أحد آخر بثلاث ليالٍ.",
            "body": [
                "اكتشف فلكيان هاويان في التلال المطلة على وستهيفن مذنباً جديداً، قبل ثلاث ليالٍ من التقاطه بتلسكوبات المسح الكبيرة. وقد سُمّي مذنب فارغا-هولم على اسم الصديقين اللذين عثرا عليه.",
                "تصوّر إيلينا فارغا وبيتر هولم الجزء نفسه من السماء من حديقة فارغا في كل ليلة صافية منذ ست سنوات، ويقارنان صور كل ليلة بصور الليلة السابقة بحثاً عن أي شيء تحرّك.",
                "قال هولم: «كان مجرد لطخة لا أكثر. كدنا نعتبره انعكاساً. ثم ظهر مرة أخرى في الليلة التالية، أبعد قليلاً، فصمتنا كلانا طويلاً».",
                "حسب الفلكيون مساره منذ ذلك الحين. يأتي المذنب من مكان بعيد خلف الكواكب، وسيكون في أقرب نقطة من الشمس أواخر مارس. ومن غير المرجح أن يصبح ساطعاً بما يكفي لرؤيته دون منظار، لكنه سيكون منظراً جميلاً في تلسكوب صغير مطلع الربيع.",
                "أكدت ثلاثة مراصد الاكتشاف حتى الآن. تقول فارغا: «التلسكوبات الكبيرة تنظر إلى مساحة واسعة من السماء بسرعة كبيرة، ونحن ننظر إلى قطعة صغيرة من السماء بصبر كبير. وفي السماء متسع لكلينا».",
            ],
        },
    },
    {
        "id": "rooftop-bees", "source": "science", "date": "Tue, 22 Dec 2026 11:20:00 GMT",
        "img": "rooftop",
        "en": {
            "title": "Rooftop gardens bring wild bees back to the city centre",
            "summary": "A three-year count found twenty-six kinds of wild bee on the city's new green roofs.",
            "body": [
                "Three summers ago, the city of Eastport began planting wild flowers on the flat roofs of its bus shelters, libraries and car parks. A count published this week found twenty-six kinds of wild bee living on them, up from eight at the start.",
                "Volunteers walked the same twenty roofs every two weeks from April to September, counting the bees they saw on each kind of flower. Most were small solitary bees that nest alone in the ground or in hollow stems, rather than honey bees.",
                "\"These bees do not travel far, a few hundred metres at most,\" said Dr. Hannah Kowal, who organised the count. \"A city centre used to be a desert for them. The roofs work like stepping stones from one park to the next.\"",
                "The best roofs were not the biggest but the ones with the most kinds of flower, flowering at different times. Roofs planted only with grass had almost no bees at all.",
                "The city plans to add forty more roofs next year and to leave some bare patches of sandy soil on each, where ground-nesting bees can dig. \"Untidy is good,\" Kowal said. \"A perfect lawn is the least useful thing you can put on a roof.\"",
            ],
        },
        "ar": {
            "title": "حدائق الأسطح تعيد النحل البري إلى وسط المدينة",
            "summary": "وجد إحصاء استمر ثلاث سنوات ستة وعشرين نوعاً من النحل البري على الأسطح الخضراء الجديدة.",
            "body": [
                "قبل ثلاثة صيوف بدأت مدينة إيستبورت زراعة الأزهار البرية على الأسطح المستوية لمظلات الحافلات والمكتبات ومواقف السيارات. ووجد إحصاء نُشر هذا الأسبوع ستة وعشرين نوعاً من النحل البري يعيش عليها، بعد أن كانت ثمانية أنواع فقط في البداية.",
                "سار متطوعون على الأسطح العشرين نفسها كل أسبوعين من أبريل إلى سبتمبر، وأحصوا النحل الذي رأوه على كل نوع من الأزهار. وكان معظمه من النحل الانفرادي الصغير الذي يعشّش وحيداً في التربة أو في السيقان المجوفة، لا نحل العسل.",
                "قالت الدكتورة هانا كوفال التي نظّمت الإحصاء: «هذا النحل لا يبتعد كثيراً، بضع مئات من الأمتار على الأكثر. كان وسط المدينة صحراء بالنسبة إليه، والأسطح الآن تعمل كحجارة عبور من حديقة إلى أخرى».",
                "لم تكن أفضل الأسطح أكبرها، بل التي فيها أكبر عدد من أنواع الأزهار التي تتفتح في أوقات مختلفة. أما الأسطح المزروعة بالعشب وحده فلم يكن فيها نحل تقريباً.",
                "تخطط المدينة لإضافة أربعين سطحاً في العام المقبل، وترك بقع من التربة الرملية العارية على كل منها ليحفر فيها النحل الذي يعشّش في الأرض. تقول كوفال: «الفوضى مفيدة. العشب المثالي أقل ما يمكن أن تضعه على سطح فائدة».",
            ],
        },
    },
    {
        "id": "ocean-sounds", "source": "science", "date": "Sun, 20 Dec 2026 15:45:00 GMT",
        "img": "waves",
        "en": {
            "title": "A sound map of the deep sea, made with floating microphones",
            "summary": "Forty drifting listeners recorded a year of whales, storms and ships across the northern ocean.",
            "body": [
                "Scientists at the Coastal Research Station have published the first year-long sound map of the deep northern ocean, recorded by forty floating microphones that drifted with the currents from one winter to the next.",
                "Each listener is the size of a fire extinguisher and sinks to a thousand metres, where the water is quiet and sound travels far. Once a week it rises to the surface, sends a summary of what it heard by satellite and sinks again.",
                "The map shows whales singing in winter in places where no one had seen them, and the low roar of storms passing hundreds of kilometres away. It also shows the steady hum of shipping lanes, which in some areas never stops.",
                "\"We could hear the ocean getting louder near the shipping routes,\" said Dr. Yusuf Amari, who leads the project. \"Whales there call more often and at a higher pitch, as people do in a noisy room.\"",
                "The team is now working with shipping companies to test whether slowing down in a few busy areas makes the sea measurably quieter. The recordings are free to download, and the station is asking schools to help listen through them.",
            ],
        },
        "ar": {
            "title": "خريطة لأصوات أعماق البحر بميكروفونات عائمة",
            "summary": "سجّلت أربعون أداة استماع عائمة عاماً كاملاً من أصوات الحيتان والعواصف والسفن في المحيط الشمالي.",
            "body": [
                "نشر علماء محطة الأبحاث الساحلية أول خريطة صوتية تغطي عاماً كاملاً لأعماق المحيط الشمالي، سجّلتها أربعون أداة استماع عائمة انجرفت مع التيارات من شتاء إلى الشتاء الذي يليه.",
                "كل أداة بحجم طفاية الحريق، وتغوص إلى عمق ألف متر حيث الماء هادئ والصوت يصل بعيداً. ومرة كل أسبوع تصعد إلى السطح، فترسل ملخصاً لما سمعته عبر الأقمار الصناعية، ثم تغوص من جديد.",
                "تُظهر الخريطة حيتاناً تغنّي في الشتاء في أماكن لم يرها فيها أحد من قبل، وهدير العواصف التي تمر على بعد مئات الكيلومترات. وتُظهر أيضاً الطنين المستمر لممرات الشحن، الذي لا يتوقف أبداً في بعض المناطق.",
                "قال الدكتور يوسف عماري الذي يقود المشروع: «كنا نسمع المحيط يزداد ضجيجاً قرب طرق الشحن. والحيتان هناك تنادي أكثر وبنبرة أعلى، كما يفعل الناس في غرفة صاخبة».",
                "يعمل الفريق الآن مع شركات الشحن لاختبار ما إذا كان تخفيف السرعة في بضع مناطق مزدحمة يجعل البحر أهدأ بشكل يمكن قياسه. والتسجيلات متاحة للتنزيل مجاناً، وتطلب المحطة من المدارس المساعدة في الاستماع إليها.",
            ],
        },
    },
]
