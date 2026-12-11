# Ely Account

Account opens a dedicated page rather than Tee customization. Open the Account
button on the restored home screen/top menu, or use `ely_account` in F1.

- Hover over avatar/banner to dim it. Click to choose PNG/JPEG/BMP in the native Windows file picker. Imports are copied to the portable user directory, converted to PNG, and proportionally limited to 4096 pixels on the longest edge. Images use cover cropping with circular/rounded clipping.
- Click the displayed name to edit it inline; Enter or an outside click ends editing. The displayed name is independent of the game nickname. About and private note are editable locally too.
- The peeking Tee uses the active classic player skin, colors, body, eyes and hand textures via the native renderer. Eyes follow the cursor; clicking the Tee temporarily closes its eyes. The feet are hidden for the peeking pose.
- Profile creation date is the actual creation date of this local profile, not a fabricated network registration date.
- Activity stores real map, server, address, session start and elapsed online time, from this version onward. New connections and map changes create separate records. Up to 128 sessions are retained; use the mouse wheel in Activity to scroll. Existing history from before this feature cannot be reconstructed.
- Orbs start at zero and remain zero until the future orb system is specified. No simulated rewards or transactions exist.
- Message, Friends and More are intentionally inert as requested. Integrations are not connected; Wishlist has an empty state.
- Profile data is in `user/ely/account/profile.json`; avatar.png/banner.png are beside it. Writes use temporary files and rename. This is a local profile, not a cloud-authenticated account.

Validation: hidden native GPU rendering at 1672x941 and 1280x720; PNG/JPEG import;
failed import preserves the previous image; profile/image persistence after restart;
two loopback DDNet sessions recorded separately; zero orbs; native eye direction/blink changes.
The native file picker is implemented with IFileOpenDialog; automated tests did not open it on the user's desktop.

This source was reconstructed from the early Ely base, with BestClient network
identity/presence/updater/Discord/voice service separation re-applied. It does not
claim that all lost November main-menu/media/HUD modifications are restored.
Original license and author notices are retained.


Профиль переработан на оригинальных PNG-панелях, рамке и кнопках пользователя. Tee над баннером временно скрыт. Изображения интерфейса не генерировались.

Тёмная версия профиля: исходные PNG используются с затемнённым оформлением. Текст профиля — Inter SemiBold. Пустая активность показывает одну серую надпись. IMG_3630.PNG и IMG_3625.PNG — начальные баннер и аватар; загруженные пользователем изображения сохраняются.


Плавность: увеличение при наведении сглажено экспоненциально, области клика не увеличиваются. Появление главного экрана и профиля — 0,22 с; секций Account — 0,20 с. При отключённых анимациях в настройках изменения происходят сразу.
Превью активности использует существующий CServerMapPreview, без элементов панорамирования/масштабирования и без обращений к сервисам BestClient. Новые записи сохраняют SHA-256, CRC, размер, локальный путь и URL карты. Камера миниатюры расположена на первой точке появления карты; если точек нет — по геометрии карты. Недоступное или несовпадающее по хешу превью не заменяется чужой картинкой. Старые записи без хеша могут использовать доступную локальную карту с тем же именем.
Проверено: две реальные локальные сессии dm1/Tutorial, разные превью, сохранение хешей/путей, промежуточные кадры наведения, входа на страницу и внутренних вкладок.

Карточки сессий используют исходное изображение с пропорциональными боковыми частями, без растягивания углов. Яркость панелей установлена ровно посередине между тёмным вариантом Smooth Maps и предыдущим осветлением. Старые записи без метаданных карты обрабатываются безопасно.

Редактирование текста прямо на месте: ник, описание и заметка используют один и тот же шрифт и геометрию в состоянии покоя и при вводе. Фон и рамка поля не рисуются, отображаются только курсор и стандартное выделение текста. Описание переносится по словам; Shift+Enter добавляет строку. Enter/Escape и щелчок вне поля завершают ввод. Штатные поля других экранов сохраняют прежний вид. Проверено попиксельным сравнением фокуса/покоя, вводом через стандартные события, заменой выделения и перезапуском.

Подсказки пустых описания и заметки рисуются как текст Inter Regular Italic (400), основной текст — Inter SemiBold (600). Новая панель IMG_3636.PNG не содержит встроенной подсказки, поэтому фон больше не маскируется фрагментом картинки. Подсказки не становятся содержимым профиля.
