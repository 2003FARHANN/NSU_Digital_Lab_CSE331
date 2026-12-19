# GitHub-এ তোলার নিয়ম (Publish checklist)

এই ফাইলটা শুধু আমাদের জন্য। রিপোজিটরি পাবলিক করার পর চাইলে মুছে দিতে পারো।

## ১. আগে এই কয়টা জিনিস ঠিক করো

- [ ] `README.md`, `docs/index.html`, `docs/theme/README.md`, `docs/theme/example-card.html`:
      সব জায়গায় `YOUR-GITHUB-NAME` বদলে নিজের GitHub ইউজারনেম লেখো
      (VS Code-এ *Edit → Replace in Files* দিয়ে একবারে হয়)।
- [ ] CubeMX-এ ক্লক **PLL ×9 (72 MHz)** করে `.ioc` ফাইল সেভ করো, তারপর সেটা `firmware/`-এ রাখো
      (যেমন `firmware/NSU_LabMate.ioc`)। Keil প্রজেক্টও রাখতে চাইলে `MDK-ARM/` ফোল্ডারটা `firmware/`-এ কপি করো;
      build-এর অপ্রয়োজনীয় ফাইল `.gitignore` নিজেই বাদ দেবে।
- [ ] `docs/report/`-এর রিপোর্টে সবার Student ID আছে। পাবলিক রিপোজিটরিতে ID দিতে না চাইলে রিপোর্টটা সরিয়ে দাও।
- [ ] `dashboard/labmate.db` কখনো আপলোড করবে না (এতে আসল কার্ড আর লোন আছে); `.gitignore` এটা আটকে রাখে।

## ২. GitHub-এ তোলা

**সবচেয়ে সহজ (ব্রাউজার দিয়ে):**

1. github.com → **New repository** → নাম `NSU-LabMate`, **Public**, কিছু টিক দিও না → *Create repository*।
2. *uploading an existing file* লিংকে চাপো।
3. zip খুলে `NSU-LabMate` ফোল্ডারের **ভেতরের সবকিছু** টেনে ছেড়ে দাও → *Commit changes*।
   (`.github` আর `.gitignore` লুকানো ফাইল; Windows-এ *View → Hidden items* চালু করে নিও।)

**git দিয়ে:**

```
cd NSU-LabMate
git init
git add .
git commit -m "NSU LabMate v1.0"
git branch -M main
git remote add origin https://github.com/YOUR-GITHUB-NAME/NSU-LabMate.git
git push -u origin main
```

## ৩. ওয়েবসাইট চালু করা (GitHub Pages)

Repository → **Settings → Pages** → *Source*: **Deploy from a branch** → *Branch*: `main`, ফোল্ডার **`/docs`** → *Save*।
১–২ মিনিট পরে সাইট পাবে: `https://YOUR-GITHUB-NAME.github.io/NSU-LabMate/`

## ৪. সুন্দর দেখানোর জন্য

- Repository-এর **About** (ডান পাশে ⚙) → Description:
  `RFID smart lab-kit locker: STM32F103 + RC522 + HC-SR04 + IR + DHT11 + Flask dashboard (NSU CSE331L)`,
  Website: Pages-এর লিংক, Topics: `stm32`, `rfid`, `embedded`, `flask`, `iot`, `nsu`
- **Releases → Create a new release** → Tag `v1.0` → `firmware/hex/NSU_LabMate.hex` আর রিপোর্টের PDF সংযুক্ত করো।
- প্রতিবার push করলে **Actions** ট্যাবে firmware build আর dashboard চেক নিজে চলবে (সবুজ ✓ মানে ঠিক আছে)।

## ৫. নিজের ওয়েবসাইটে যোগ করা

`docs/theme/` ফোল্ডারটা নিজের সাইটে কপি করো, তারপর `docs/theme/example-card.html`-এর কার্ডটা পেস্ট করো।
বিস্তারিত: [docs/theme/README.md](docs/theme/README.md)।
