## Smart Life lamp shortcut

Control a lamp from the LG remote without opening Home+. The owner confirmed playback continued in Netflix, YouTube and on HDMI.

1. Install **HomePlus-0.35.2.ipk** over the existing installation. Open **Settings → Smart Home → Remote Controls**.
2. Select a Smart Life lamp and choose **Turn on**, **Turn off** or **Toggle on/off**. Enable the shortcut.
3. In Magic Mapper, select an unused button and choose **Default action → Devices & automation → Call a URL**.
4. Enter the private URL shown on the TV. Select **POST**, leave **Headers** and **Payload** empty and save.

The shortcut accepts requests only on the TV. It uses a separate revocable key for the selected lamp. Keep the URL private. Disabling the shortcut invalidates the URL. Smart Life still needs access to Tuya.

This is a binary release based on 0.35.0. The automatically generated source archives contain the earlier source and release packaging files. Use the IPK below for 0.35.2.

SHA-256 `4db7a8dad6b7537c8967da298ed6898beced4689a5d8bf691134c2e490ab2d61`
