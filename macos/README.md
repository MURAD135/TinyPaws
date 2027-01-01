# TinyPaws for macOS · 0.5.0-alpha.1
إنشاء وتطوير مراد عدنان خيون · Created & Developed by Murad Adnan Khayoon  
Copyright © 2026 Murad Adnan Khayoon.

**حزمة شيفرة مصدرية وتجربة بناء محلية.** لم يُبنَ ملف Mac تنفيذي أو يُشغّل على macOS في بيئة التسليم الحالية. يتضمن الأرشيف تطبيقًا أصليًا مكتوبًا بـ Objective‑C++ وAppKit، ومحرك C++20 المشترك والأصول والاختبارات وملف إنشاء التطبيق.

## طريقة التجربة على Mac

1. استخدم جهاز Mac مع أدوات Xcode أو Apple Command Line Tools الحديثة وSDK macOS. يستهدف المشروع مبدئيًا macOS 12 فأحدث. فكّ الأرشيف كاملًا في مجلد محلي قابل للكتابة، واحتفظ بمجلدات macos وsrc وtests في المستوى نفسه.
2. افتح macos/Build.command. يمكنك أيضًا تشغيل `bash macos/Build.command` من جذر الشيفرة المفكوكة. إذا اعترضت سياسة الأمان فلا تغيّرها. لا يستخدم السكربت sudo ولا ينزّل مكونات أو شهادات.
3. يبني السكربت الاختبارات المشتركة أولًا ويوقف البناء عند رفضها. عند النجاح ينشئ مجلدًا جديدًا داخل build-mac ويطلب من Apple Clang بناء TinyPaws.app لمعالجات Apple Silicon وIntel. يراجع المعماريتين والتوقيع المحلي ويشغّل الملف الناتج في نمط فحص الموارد قبل الضغط وبعد فك الحزمة. يتحقق الفحص من هوية الحزمة والأيقونة ونصوص عربية وإنجليزية ومن أبعاد وشفافية 151 صورة. لا يفتح وضع الفحص نافذة ولا يعدّل تفضيلاتك. من Finder افتح التطبيق الناتج فقط بعد نجاح البناء والتحقق.
4. ابحث عن رمز القط في شريط القوائم. بدّل اللغة واضبط الحجم والأداء والسلوك. انقر بزر الفأرة الأيمن على حيوان لعرض الألعاب والحركات. افتح «الحركات والألعاب» من شريط القوائم لاختيار حيوان بعينه عند تفعيل تمرير النقر، واضبط «النشاط» لتغيير وتيرته دون التأثير على أي رفيق. الإنهاء من قائمة القط يوقف العملية. لا يستبدل هذا البناء أي نسخة سابقة.

## حدود هذه التجربة

- يشمل المحرك خمسة حيوانات، حملًا بالماوس وإفلاتًا ورجًّا، مطاردة متبادلة وخمس ألعاب، وحدود المساحة المرئية فوق Dock والانتقال بالسحب. يستخدم نافذة مستقلة غير منشّطة لكل حيوان مع قائمة نظام. يراعي إخطارات نوم الشاشة والجلسة ووضع الطاقة المنخفضة. إعدادات الواجهة تحفظ محليًا في نطاق تجريبي مستقل.
- واجهة Mac قائمة أصلية. لا تشمل معرض Windows نفسه أو تعديل الأسماء أو استثناء التطبيقات أو تتبّع حواف نوافذ تطبيقات أخرى. لا يطلب هذا الإصدار صلاحيات قراءة الشاشة أو إمكانية الوصول إلى التطبيقات الأخرى. وجود لوحة عبر Spaces وتفاعل شفافية حوافها مع النقر وملء الشاشة يحتاج إلى اختبار فعلي.
- لم تُختبر حزمة macOS على معالج فعلي أو عبر Gatekeeper أو VoiceOver. لا توجد هوية Apple Developer أو شهادة توزيع أو توثيق notarization. التوقيع المحلي المؤقت داخل سكربت البناء لا يكفي للتوزيع العام. لا تستنتج من نجاح MSVC على Windows أن Apple Clang قَبِل AppKit.
- عند تعذر التشغيل استخدم ملف Windows المخصص له إن كان لديك جهاز Windows. احتفظ بإصدار Mac السابق إذا وُجد. لا ترسل بيانات شخصية أو مسارات داخلية مع الملاحظات.

## Developer notes

Open the extracted root containing src, tests and macos. Run the local build from that root. Xcode must include a macOS SDK with AppKit, Foundation and the supported arm64 and x86_64 targets. The Apple script builds a universal local preview and archives it on the Mac. It never uploads, notarizes or registers a certificate. No Windows component is required to run the built Mac app. The archive check is a no-window resource check, not proof that the menu or overlays work in a real session. The actions menu is populated on opening using [NSMenuDelegate](https://developer.apple.com/documentation/appkit/nsmenudelegate/menuneedsupdate%28_%3A%29?language=objc). Windows-only artwork generators have already produced the bundled PNG strips. [Apple universal builds](https://developer.apple.com/documentation/apple-silicon/building-a-universal-macos-binary) · [NSScreen](https://developer.apple.com/documentation/appkit/nsscreen).

The macOS test checklist covers native build and startup on each target, tray visibility, zero to five pets, names of controls in both languages, Dock on each side, Retina and mixed monitors, drag and shake on monitor handoff, delayed toy touches, pause/hide, click-through recovery, Spaces, sleep/wake, energy and memory through Activity Monitor and Instruments, and a clean quit. Record each result separately. Until those checks are run this is an unqualified source preview.
