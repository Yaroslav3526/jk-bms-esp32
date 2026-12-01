# Переклади вебінтерфейсу: український текст сторінки -> англійський.
# Після змін запустіть з кореня проєкту: python3 tools/i18n/build.py (перевіряє повноту й генерує src/web_i18n.h).

EN = {
# панель, вкладки, перемикачі
"Екран":"Fit",
"Вмістити в екран (зараз {0}). Кнопки − / + задають масштаб вручну":"Fit to screen (now {0}). Use − / + to set the zoom manually",
"Натисніть, щоб повернути «Вмістити в екран»":"Click to return to “Fit to screen”",
"Масштаб сторінки":"Page zoom","Зменшити":"Zoom out","Збільшити":"Zoom in","Вигляд":"View",
"Поруч":"All","Окремо":"Single","Відкрити детально":"Open details",
"Статус":"Status","Статистика":"Statistics","Налаштування":"Settings",
"Налаштування JK BMS":"JK BMS settings","Статистика JK BMS":"JK BMS statistics",
# час і одиниці
"{0} д {1} год":"{0} d {1} h","{0} год {1} хв":"{0} h {1} min","{0} хв":"{0} min","0 хв":"0 min","{0} д":"{0} d",
"мВ":"mV","кВт·год":"kWh","{0} КБ":"{0} KB","год:хв, кВт·год":"h:mm, kWh",
"Нд":"Sun","Пн":"Mon","Вт":"Tue","Ср":"Wed","Чт":"Thu","Пт":"Fri","Сб":"Sat",
# сторінка Статус
"Очікую дані":"Waiting for data","BMS на зв’язку":"BMS online","Немає зв’язку":"Offline",
"Підключення…":"Connecting…",
"Очікую дані від BMS ({0}). Якщо BMS не знаходиться автоматично, оберіть її в <a href=\"/settings\">налаштуваннях</a>.":
  "Waiting for BMS data ({0}). If the BMS is not found automatically, select it in <a href=\"/settings\">Settings</a>.",
"Очікую дані від BMS ({0}).":"Waiting for BMS data ({0}).","Очікую дані від BMS.":"Waiting for BMS data.",
"Заряджання":"Charging","Розряджання":"Discharging","Спокій":"Idle",
"Заряд":"Charge","Розряд":"Discharge","Баланс":"Balance",
"Час до повного заряду":"Time to full","Час до розряду":"Time to empty","До заряду":"To full","До розряду":"To empty",
"{0} шт., Δ {1} мВ":"{0} cells, Δ {1} mV","Невідома помилка, біт {0}":"Unknown error, bit {0}",
"Батареї":"Batteries","Усі BMS на зв’язку":"All BMS online","Немає зв’язку з пристроєм":"No connection to the device",
"Комірки":"Cells","Максимум":"Maximum","Мінімум":"Minimum","Нижній рядок: опір дроту балансування":"Bottom line: balance wire resistance",
"Сповіщення BMS":"BMS alarms","Напруга":"Voltage","Струм":"Current","Залишок":"Remaining","Δ комірок":"Cell Δ","Темп.":"Temp.",
"Сьогодні":"Today","Сьог.":"Today","Від батареї":"On battery","Віддано":"Discharged",
"Напруга батареї":"Battery voltage","Потужність":"Power","Залишок ємності":"Remaining capacity","Номінальна ємність":"Nominal capacity",
"Цикли":"Cycles","Ємність за цикли":"Cycle capacity","Середня комірка":"Average cell","Різниця напруг":"Cell voltage delta",
"Струм балансування":"Balancing current","Температура MOS":"MOSFET temperature","Температура T1":"Temperature T1",
"Температура T2":"Temperature T2","Стан батареї (SOH)":"State of health (SOH)","Загальний час роботи":"Total runtime",
"Від батареї сьогодні":"On battery today","Віддано сьогодні":"Discharged today",
# тривоги BMS (Bluetooth)
"Опір дроту балансування":"Balance wire resistance","Перегрів MOSFET":"MOSFET overtemperature",
"Кількість комірок не збігається з налаштуваннями":"Cell count does not match the settings",
"Батарея повністю заряджена":"Battery fully charged","Перенапруга батареї":"Battery overvoltage",
"Перевищення струму заряду":"Charge overcurrent","Коротке замикання при заряді":"Short circuit while charging",
"Перегрів при заряді":"Charge overtemperature","Низька температура при заряді":"Charge undertemperature",
"Помилка зв’язку з копроцесором":"Coprocessor communication error","Низька напруга комірки":"Cell undervoltage",
"Низька напруга батареї":"Battery undervoltage","Перевищення струму розряду":"Discharge overcurrent",
"Коротке замикання при розряді":"Short circuit while discharging","Перегрів при розряді":"Discharge overtemperature",
"Несправність MOSFET заряду":"Charge MOSFET fault","Несправність MOSFET розряду":"Discharge MOSFET fault",
"GPS відключено":"GPS disconnected","Змініть пароль BMS":"Change the BMS password","Не вдалося увімкнути розряд":"Discharge could not be enabled",
"Перегрів батареї":"Battery overtemperature","Несправність датчика температури":"Temperature sensor fault",
"Несправність модуля PL":"PL module fault","Не вдалося зняти захист від КЗ":"Short-circuit protection could not be released",
"Розряд: струмовий захист II":"Discharge overcurrent protection II","Розряд: струмовий захист III":"Discharge overcurrent protection III",
"Низька температура при розряді":"Discharge undertemperature","Віддалене блокування GPS":"GPS remote lock",
# тривоги BMS (UART)
"Мала залишкова ємність":"Low remaining capacity","Перенапруга при заряді":"Charge overvoltage","Низька напруга при розряді":"Discharge undervoltage",
"Велика різниця напруг комірок":"Large cell voltage difference","Перегрів у боксі батареї":"Battery box overtemperature",
"Низька температура батареї":"Battery undertemperature","Перенапруга комірки":"Cell overvoltage",
"Захист 309_A":"Protection 309_A","Захист 309_B":"Protection 309_B",
# сторінка Статистика
"Розряд":"Discharge","розряд":"discharge","заряд":"charge","спокій":"idle",
"Зараз <b>{0}</b> з {1}":"Now <b>{0}</b> since {1}","Стан ще не визначено: чекаю дані від BMS":"State not known yet: waiting for BMS data",
"кінець заряду":"end of charge","попередній стан":"previous state","початок обліку":"tracking started",
"{0} тривав {1}":"{0} lasted {1}","триває з {0}":"ongoing since {0}",
"Заряд завершено о <b>{0}</b>, SOC {1}%, заряд тривав {2}":"Charge finished at <b>{0}</b>, SOC {1}%, charging took {2}",
"Заряд триває":"Charging in progress","За цю добу заряд не завершувався":"No charge finished on this day",
"Годинник плати ще не синхронізовано, тому статистика поки не збирається. Час підтягнеться з інтернету автоматично.":
  "The board clock is not synchronized yet, so statistics are not being collected. The time will be fetched from the internet automatically.",
"Згорнути":"Collapse","Показати всі дні ({0})":"Show all days ({0})",
"Переходи сьогодні":"Transitions today","Переходи, {0}":"Transitions, {0}",
"час плати {0}":"board time {0}","час не синхронізовано":"clock not synchronized",
"Заряджено":"Charged","Періодів розряду":"Discharge periods","Найдовший розряд":"Longest discharge","Час заряду":"Charging time",
"SOC за добу":"SOC range","Дані від BMS":"BMS data","За цю добу переходів немає.":"No transitions on this day.",
"По днях":"By day","Дата":"Date","Від бат.":"On batt.","Розряди":"Disch.","SOC мін":"SOC min",
"Час у форматі год:хв, енергія в кВт·год. Натисніть на день, щоб побачити переходи заряд/розряд.":
  "Time in h:mm, energy in kWh. Click a day to see its charge/discharge transitions.",
"CSV по днях":"CSV by day","CSV переходів":"CSV of transitions","Розрядів":"Discharges","Найдовший":"Longest","Останні дні":"Recent days",
# сторінка Налаштування
"Мова / Language":"Мова / Language","Мова інтерфейсу":"Interface language","Українська":"Українська",
"Помилка {0}":"Error {0}","Пристрій не відповідає":"The device is not responding","Збережений пароль (без змін)":"Saved password (unchanged)",
"Точка доступу {0}":"Access point {0}",
"Підключено до мережі «{0}», адреса {1} (або http://{2}.local). Точка доступу скоро вимкнеться.":
  "Connected to “{0}”, address {1} (or http://{2}.local). The access point will turn off soon.",
"Не вдалося підключитися до «{0}»: {1}. Плата повторює спробу щохвилини; можна перевірити пароль або обрати іншу мережу нижче.":
  "Could not connect to “{0}”: {1}. The board retries every minute; check the password or choose another network below.",
"Пристрій працює як точка доступу «{0}». Оберіть свою мережу Wi-Fi нижче, щоб підключити його.":
  "The device is running as access point “{0}”. Choose your Wi-Fi network below to connect it.",
"Підключено до «{0}», {1}, сигнал {2} dBm":"Connected to “{0}”, {1}, signal {2} dBm","Немає підключення до «{0}»":"Not connected to “{0}”",
": {0} (код {1})":": {0} (code {1})","Мережу ще не налаштовано":"No network configured yet",
", без відповіді {0} раз":", no response {0} times",", {0} dBm, протокол {1}":", {0} dBm, protocol {1}","(автопошук)":"(auto search)",
"Стан: {0}":"State: {0}",", топік {0}/…":", topic {0}/…",
"Прошивка":"Firmware","{0} КБ (мінімум {1}, найбільший блок {2} КБ)":"{0} KB (minimum {1}, largest block {2} KB)","{0} МБ, вільно {1} МБ":"{0} MB, {1} MB free","Час роботи":"Uptime","Вільна пам’ять":"Free memory","Час":"Time","(з браузера)":"(from the browser)",
"не синхронізовано":"not synchronized","днів {0}, переходів {1}, флеш {2} з {3} КБ":"{0} days, {1} transitions, flash {2} of {3} KB",
"флеш недоступний":"flash unavailable","кадрів {0}, помилок CRC {1}":"{0} frames, {1} CRC errors",
"Пошук мереж…":"Scanning…","Знайти мережі":"Scan networks","Мереж не знайдено. Спробуйте ще раз.":"No networks found. Try again.",
"відкрита":"open","захищена":"secured",
"Після підключення інтерфейс буде за адресою http://{0}.local або за IP-адресою, яку видасть роутер. Якщо підключитися не вдасться, знову з’явиться точка доступу «{1}».":
  "Once connected, the interface will be at http://{0}.local or at the IP address assigned by the router. If the connection fails, the “{1}” access point will appear again.",
"Батарея {0}":"Battery {0}","Пошук BMS…":"Searching…","Знайти BMS поруч":"Find nearby BMS",
"Пристроїв не знайдено. Перевірте, що BMS увімкнена і телефон від неї відключений.":"No devices found. Make sure the BMS is on and your phone is disconnected from it.",
"Без назви":"Unnamed","вибрано,":"selected,","Вмістити в екран (рекомендовано)":"Fit to screen (recommended)",
"Оберіть файл …-ota.bin":"Choose the …-ota.bin file",
"Це повний образ для першого встановлення. Через веб завантажуйте файл …-ota.bin":"This is the full image for the first installation. For web updates upload the …-ota.bin file",
"Готово":"Done","Помилка оновлення":"Update failed","Зв’язок перервано під час завантаження":"The connection was lost during the upload",
"Завантаження… не вимикайте живлення":"Uploading… do not power off","Скинути Wi-Fi, BMS і MQTT до заводських значень?":"Reset Wi-Fi, BMS and MQTT to factory defaults?",
"Назва мережі (SSID)":"Network name (SSID)","Пароль":"Password","Показати пароль":"Show password","Зберегти і підключитися":"Save and connect",
"Поки ESP32 підключений до BMS, додаток JK на телефоні не зможе з нею з’єднатися — BMS приймає лише одне BLE-підключення. Автопошук бере найближчу JK BMS, яку ще не вибрано для іншої батареї, і запам’ятовує її адресу.":
  "While the ESP32 is connected to a BMS, the JK app on your phone cannot connect to it — the BMS accepts only one BLE connection. Auto search picks the nearest JK BMS not yet assigned to another battery and remembers its address.",
"Надсилати дані через MQTT":"Send data over MQTT","Сервер":"Server","Порт":"Port","Користувач":"Username","Базовий топік":"Base topic",
"Період, с":"Interval, s","Префікс discovery":"Discovery prefix","Зберегти":"Save",
"Вигляд на цьому пристрої":"Display on this device","Масштаб сторінок":"Page zoom",
"«Вмістити в екран»: на ПК сторінки «Статус» і «Статистика» масштабуються так, щоб уся сторінка вміщалась у вікно без прокрутки (80–200 %), — зручно для монітора чи планшета як табло. Налаштування — 100 %, на екранах ширших за Full HD більші. На телефоні — 100 %. Зберігається в браузері: на кожному пристрої свій. Те саме — кнопками − / + на «Статусі» і «Статистиці».":
  "“Fit to screen”: on a PC the Status and Statistics pages are scaled so the whole page fits the window without scrolling (80–200 %) — handy for a monitor or tablet used as a dashboard. Settings stay at 100 %, larger on screens wider than Full HD. Phones always use 100 %. Stored in the browser, so each device has its own setting. The − / + buttons on Status and Statistics do the same.",
"Система":"System",
"Перенесення статистики":"Transfer statistics",
"Копія містить усю статистику: підсумки діб, переходи заряд/розряд, поточну добу й лічильники енергії. Так статистику можна перенести на іншу плату (наприклад, з ESP32-C3 на ESP32-S3) або зберегти резервну копію.":
  "The backup contains all statistics: daily totals, charge/discharge transitions, the current day and the energy counters. Use it to move the statistics to another board (for example from an ESP32-C3 to an ESP32-S3) or to keep a backup.",
"Завантажити копію":"Download backup","Відновити з файлу копії (*.jkstats)":"Restore from a backup file (*.jkstats)","Відновити":"Restore",
"Записи з копії додаються до наявних: дублікати відкидаються, а доба, яку записали обидві плати, сумується. Батарея 1 з копії стає батареєю 1 тут, батарея 2 — батареєю 2. Поточна доба й лічильники енергії додаються до поточних, тому ту саму копію можна відновити лише один раз.":
  "Records from the backup are added to the existing ones: duplicates are dropped, and a day recorded by both boards is summed. Battery 1 in the backup becomes battery 1 here, battery 2 becomes battery 2. The current day and the energy counters are added to the current ones, so the same backup can be restored only once.",
"Оберіть файл копії (*.jkstats)":"Choose a backup file (*.jkstats)","Завантаження…":"Uploading…","Ім’я пристрою в мережі (hostname, mDNS)":"Device network name (hostname, mDNS)","Потужність передавача Wi-Fi":"Wi-Fi transmit power",
"7 дБм":"7 dBm","8,5 дБм (рекомендовано для ESP32-C3 SuperMini)":"8.5 dBm (recommended for ESP32-C3 SuperMini)","11 дБм":"11 dBm","13 дБм":"13 dBm",
"15 дБм":"15 dBm","17 дБм":"17 dBm","19,5 дБм (максимум)":"19.5 dBm (maximum)",
"Якщо плата не підключається до роутера або часто відпадає, залиште 8,5 дБм: на повній потужності ESP32-C3 SuperMini часто працює нестабільно. Більшу потужність варто пробувати лише на інших платах.":
  "If the board cannot connect to the router or keeps dropping off, keep 8.5 dBm: at full power the ESP32-C3 SuperMini is often unstable. Try higher power only on other boards.",
"Зберегти і перезавантажити":"Save and restart","Оновлення прошивки (файл …-ota.bin або firmware.bin)":"Firmware update (…-ota.bin or firmware.bin file)",
"Завантажити прошивку":"Upload firmware","Перезавантажити":"Restart","Скинути всі налаштування":"Reset all settings",
"Підключати цю батарею":"Connect this battery","Назва (вкладка на головній, пристрій у Home Assistant)":"Name (tab on the Status page, device in Home Assistant)",
"Підключення":"Connection","UART (порт GPS)":"UART (GPS port)","MAC-адреса BMS (порожньо — автопошук)":"BMS MAC address (empty — auto search)",
"Протокол":"Protocol","RX плати (до TX BMS)":"Board RX (to BMS TX)","TX плати (до RX BMS)":"Board TX (to BMS RX)",
"Роз’єм GPS на BMS: TX BMS → RX плати, RX BMS → TX плати, GND → GND. VBAT на плату не подавати, лише на вхід DC-DC. Через UART BMS не передає опори дротів, струм балансування і SOH. Зміна підключення застосовується після перезавантаження.":
  "BMS GPS connector: BMS TX → board RX, BMS RX → board TX, GND → GND. Never feed VBAT to the board, only to the DC-DC input. Over UART the BMS does not report wire resistances, balancing current or SOH. Connection changes apply after a restart.",
"Автопошук":"Auto search","Автоматично":"Automatic","JK02_24S (BMS з HW до 11.x)":"JK02_24S (BMS with HW before 11.x)","JK02_32S (HW 11.x і новіші)":"JK02_32S (HW 11.x and newer)",
}
EN_HTML = {
"hWifi":'If the device cannot connect to the network, it starts an open access point “<b id="apName"></b>”; the settings page will then be at 192.168.4.1. Holding the BOOT button for 5 seconds clears the Wi-Fi settings.',
"thOut":'Out',"thIn":'In',   # вузька таблиця «Останні дні» в картці «Поруч»
"hRaw":'Raw frames for protocol diagnostics: <span id="rawLinks"></span>. <a href="/api/data" target="_blank">JSON data</a>.',
}
