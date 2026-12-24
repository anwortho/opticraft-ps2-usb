# دليل تجميع وتشغيل OptiCraft Heritage PS2 + تطبيق Redmi 13C عبر كابل USB العادي

تم تعديل المشروع بالكامل ليدعم **المسار ب** (كابل USB بيانات عادي بين **PS2 Slim** وهاتف **Redmi 13C**) باستخدام بروتوكول **Android Open Accessory (AOA v1)** دون الحاجة لروت أو محول Ethernet.

---

## ما تم إضافته وتعديله في المشروع

1. **تعريف PS2 IOP (`ps2_aoa_irx/`)**:
   - `usb_aoa.c` و`irx_imports.h` و`Makefile`: تعريف يعمل فوق `usbd.irx` يحوّل هاتف Redmi 13C تلقائياً لوضع AOA ويفتح جسر SIF RPC (`0x004F4301`) دون المساس بفلاشة الألعاب.
2. **طبقة الشبكة المعدّلة في اللعبة (`src/ps2/`)**:
   - `src/ps2/network/Ps2UsbAoaProtocol.h`: بروتوكول إطارات ثنائية خفيف (8 بايت Header).
   - `src/ps2/network/Ps2UsbAoaBridge.{h,cpp}`: عميل SIF RPC يدير حتى 8 اتصالات TCP/UDP متزامنة.
   - تم تعديل `Ps2Network.cpp` و`JavaNetwork_ps2.cpp` لتفعيل الجسر عبر الخيار `PS2_USB_AOA_BRIDGE`.
3. **نظام البناء (`cmake/ps2.cmake` و`CMakePresets.json`)**:
   - تمت إضافة خيار `PS2_USB_AOA_BRIDGE` وبريسيت جديد **`ps2-usb-aoa-release`**.
   - سكربتات تجميع سريعة: `tools/build_ps2_usb_aoa.sh` (Linux/WSL2) و`tools/build ps2 usb aoa.bat` (Windows).
4. **تطبيق الأندرويد لهاتف Redmi 13C (`android_usb_bridge/`)**:
   - مشروع Kotlin / Gradle جاهز للفتح في **Android Studio** وبناء ملف APK مباشرة.
   - يمرّر الإنترنت للعبة OptiCraft فقط عبر Foreground Service ويحمل واجهة عربية تعرض حالة الاتصال وعدد البايتات.

---

## أولاً: تجميع تطبيق PS2 (`usb_aoa.irx` + `OptiCraft.elf`)

داخل بيئة **WSL2 / Linux** المثبّت فيها `ps2dev` و`ps2sdk`:

```bash
chmod +x tools/build_ps2_usb_aoa.sh
./tools/build_ps2_usb_aoa.sh
```

سيتم إنتاج الملفات التالية تلقائياً:
- `ps2_aoa_irx/usb_aoa.irx`
- `bin/ps2/usb/MCBETA/OptiCraft.elf`
- `bin/ps2/usb/MCBETA/data/irx/usb_aoa.irx`

*(على Windows يمكن تشغيل `tools\build ps2 usb aoa.bat` مع توفر `psdevwindows` و`CMake` و`make`.)*

---

## ثانياً: تجميع تطبيق الهاتف (Redmi 13C APK)

1. افتح مجلد **`android_usb_bridge/`** في **Android Studio**.
2. انتظر انتهاء Gradle Sync.
3. اختر **Build → Build Bundle(s) / APK(s) → Build APK(s)**.
4. ثبّت ملف APK الناتج على هاتف **Redmi 13C**.
5. *(مهم لهواتف Xiaomi/Redmi)*: من **إعدادات التطبيق → موفّر البطارية** اختر **بلا قيود (No restrictions)** حتى لا يوقف نظام HyperOS/MIUI الخدمة في الخلفية.

---

## ثالثاً: التشغيل من uLaunchELF على PS2 Slim

1. انسخ مجلد `bin/ps2/usb/MCBETA/` إلى جذر الفلاشة ليصبح المسار:
   ```
   mass:/MCBETA/OptiCraft.elf
   mass:/MCBETA/assets.pak
   mass:/MCBETA/data/irx/usb_aoa.irx
   mass:/MCBETA/data/irx/usbd.irx
   ```
   *(احرص على وضع ملف `assets.pak` الأصلي بجانب `OptiCraft.elf`.)*
2. ضع الفلاشة في **المنفذ الأول** للـ PS2 Slim.
3. وصّل هاتف **Redmi 13C** بكابل **USB بيانات أصلي/موثوق** في **المنفذ الثاني** للـ PS2 Slim.
4. شغّل `mass:/MCBETA/OptiCraft.elf` من **uLaunchELF**.
5. سيطلب الهاتف إذن USB Accessory تلقائياً → اضغط **موافق (OK)** ليبدأ تمرير الإنترنت للعبة مباشرة!
