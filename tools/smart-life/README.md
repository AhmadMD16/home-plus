# Smart Life setup

The Smart Home panel (**Smarta hem**) starts in demo mode when no configuration exists. Demo devices reset on reopening. Real controls use Tuya Cloud and require an internet connection. No always-on computer is required.

1. Create a Smart Home project on the [Tuya developer platform](https://platform.tuya.com/). Check its access period, API limits and costs. This version supports Central Europe and Western Europe. Use the region that hosts your account.
2. Enable device status and control permissions and link your Smart Life app account under **Devices → Link Tuya App Account**. Grant access only to the devices you intend to control.
3. On your computer run `python3 tools/smart-life/HomePlus-Smart-Life.py` from the source directory. The Swedish prompts ask for the region, Access ID, hidden Access Secret, rooms and devices. Use the project credentials locally. Keep them out of GitHub issues, screenshots and chat.
4. Put the dimmable or RGB light first in each room. Choose the correct switch code for each device. The widget supports up to 20 rooms and five devices per room. Brightness and colour use compatible Tuya v2 functions. Fans and plugs support power only.
5. Use the helper’s transfer option only if you already have trusted SSH access to the TV. Check the TV address and host key. The helper asks before replacing the configuration. Leave the address blank to save the private file in your home directory instead. The service expects `/var/lib/homeplus/smart-life.json` with file mode 600.
6. Reopen the panel. Try one light first. Press OK on the room name to read the current status. The panel checks the selected device up to three more times after a delayed switch or dimming response. An offline device can report stale data.

[Instructions in Swedish](Las-mig.txt)
