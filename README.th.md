<p align="center"><img src="assets/branding/wsm-icon.png" width="128" alt="ไอคอน WSM-Desktop"></p>
<h1 align="center">WSM-Desktop</h1>
<p align="center"><strong>รัน macOS ได้ทั้งระบบ บน Windows</strong></p>
<p align="center"><a href="README.md">English</a> · <a href="https://github.com/thirawat27/WSM-Desktop/releases/latest">ดาวน์โหลด</a> · <a href="docs/GUIDE.md">คู่มือ (อังกฤษ)</a></p>

WSM-Desktop รัน macOS ตัวเต็มบน PC ของคุณ ไม่ใช่แค่เปิดแอป Mac มีครบทั้งเดสก์ท็อป Dock แถบเมนู Finder, System Settings และ Terminal ไฟล์และการตั้งค่าอยู่ต่อทุกครั้งที่เปิด เป็น macOS จริงในเครื่องเสมือน ใช้การ์ดจอของคุณวาดภาพ

ใช้ได้ 2 แบบ สลับได้ที่ **Settings > Display**

- **Full desktop** เห็น macOS ทั้งระบบในหน้าต่างเดียวหรือเต็มจอ เหมือนใช้เครื่อง Mac
- **App windows** ใช้ macOS ตัวเดียวกัน แต่แอปแต่ละตัวมีหน้าต่าง ปุ่มบนทาสก์บาร์ และรายการในเมนู Start ของ Windows

เป็นรุ่นแยกอิสระที่พัฒนาต่อจาก [WSM ของ mxhm11cr](https://github.com/mxhm11cr/WSM) เวอร์ชัน 0.2.7 ดู[สิ่งที่ต่างจากต้นฉบับ](docs/DESKTOP-EDITION.md)

> [!NOTE]
> โปรแกรมยังอยู่ระหว่างพัฒนา ควรสำรองเอกสารสำคัญไว้เสมอ และสัญญาอนุญาตของ Apple ให้ใช้ macOS บนเครื่องของ Apple เท่านั้น โปรดอ่านก่อนใช้งาน

## ทำอะไรได้บ้าง

| อยากทำ | วิธีทำ |
|---|---|
| ติดตั้งแอป Mac | ลากไฟล์ `.dmg`, `.pkg` หรือ `.app` ใส่หน้าต่าง WSM หรือดับเบิลคลิกใน File Explorer |
| เปิดแอป Mac | คลิกใน WSM หรือค้นหาในเมนู Start |
| เห็น Mac ทั้งเครื่อง | กด **Mac desktop** ที่แถบด้านล่าง |
| เปิดไฟล์ Windows ในแอป Mac | ดูใต้ **Windows** ใน Finder โฟลเดอร์ Desktop, Documents, Downloads อยู่ในแถบข้าง |
| ใช้กล้องของ PC ในแอป Mac | **Devices** แล้วกด **Connect** ข้างชื่อกล้อง |
| ส่งอุปกรณ์ USB ให้ macOS | **Devices > Connect** อุปกรณ์ส่วนใหญ่ต้องติดตั้ง [UsbDk](docs/DEVICES.md#usb-devices) ก่อน |
| แอป Mac ต่อเน็ตไม่ได้ | **Network** แล้วกด **Repair connection** |
| คืนหน่วยความจำให้ Windows | กด **Pause** หรือเปิด **Settings > macOS > Free memory when idle** |

## สิ่งที่ต้องมี

| | ขั้นต่ำ | แนะนำ |
|---|---|---|
| Windows | 10 (21H2) หรือ 11 บน Intel/AMD | 11 |
| หน่วยความจำ | 6 GB | 16 GB และ 24 GB สำหรับ Full desktop |
| พื้นที่ว่าง | ราว 60 GB ตอนติดตั้ง เหลือใช้จริงราว 20 GB | 100 GB บน SSD |
| การ์ดจอ | รุ่นใดก็ได้ ถ้าไม่มี Vulkan 1.3 จะไม่มีการเร่งกราฟิก | ไดรเวอร์รองรับ Vulkan 1.3 |

เปิด Virtualization ใน BIOS/UEFI และเปิด **Windows Hypervisor Platform** ใน *Turn Windows features on or off*

## ติดตั้ง

1. ดาวน์โหลด `WSM-Desktop-Setup-<version>.exe` จาก [Releases](https://github.com/thirawat27/WSM-Desktop/releases/latest) ตัวติดตั้งยังไม่ได้ลงลายเซ็นดิจิทัล SmartScreen จึงอาจเตือน ให้เทียบ checksum กับที่ประกาศไว้ก่อนเปิด
   ```powershell
   Get-FileHash .\WSM-Desktop-Setup-1.0.1.exe -Algorithm SHA256
   ```
2. เปิด WSM แล้วทำตาม 3 ขั้น WSM จะดาวน์โหลด macOS จาก Apple โดยตรง ใช้เวลาราว 40–60 นาทีบน SSD
3. ลากแอป Mac ใส่หน้าต่าง

ถ้ามี WSM หรือ WSM-Desktop อยู่แล้ว ติดตั้งทับได้เลย macOS แอป และการตั้งค่าจะอยู่ครบ

## ตัวอย่าง

**ประชุมใน FaceTime ด้วยกล้องโน้ตบุ๊ก**

1. เปิด macOS แล้วกด **Devices**
2. กด **Connect** ข้างชื่อกล้อง
3. เปิดแอป Mac แล้วเลือกกล้องชื่อเดียวกัน กล้องจะเปิดเฉพาะตอนที่แอปใช้ภาพ

**แก้ไฟล์จาก Documents ของ Windows ใน Pages**

เปิด Pages เลือก **File > Open** แล้วเลือก **Windows Documents** ในแถบข้าง กดบันทึกแล้วไฟล์ใน Windows จะเปลี่ยนตามทันที

**ให้ Safari ใน Mac เปิดเว็บที่รันอยู่บน Windows**

รันเซิร์ฟเวอร์บน Windows ตามปกติ แล้วใน Safari ใช้ `10.0.2.2` แทน `localhost` เช่น `http://10.0.2.2:3000`

**สั่ง WSM จาก PowerShell**

```powershell
Invoke-RestMethod http://127.0.0.1:17421/api/vm/status      # ดูสถานะ
Invoke-RestMethod http://127.0.0.1:17421/api/vm/sleep -Method Post   # พัก macOS
```

## เอกสารทั้งหมด

เอกสารละเอียดเป็นภาษาอังกฤษ: [คู่มือ](docs/GUIDE.md) · [อุปกรณ์](docs/DEVICES.md) · [เครือข่าย](docs/NETWORK.md) · [แก้ปัญหา](docs/TROUBLESHOOTING.md) · [API](docs/API.md) · [ประสิทธิภาพ](docs/PERFORMANCE.md) · [การพัฒนา](docs/DEVELOPMENT.md)

## สิ่งที่ยังทำไม่ได้

- แอปที่สร้างมาเฉพาะ Apple silicon เพราะเครื่องเสมือนเป็น Intel
- AirDrop และ iPhone Mirroring ส่วน iMessage และบริการที่ผูกกับเครื่อง Apple จริงอาจเข้าสู่ระบบไม่ได้
- ไฟล์ `.exe`, `.apk`, `.ipa`
- การอัปเดต macOS ถูกปิดไว้ เพราะอาจทำให้เครื่องเสมือนบูตไม่ขึ้น

## สัญญาอนุญาตและเครดิต

WSM เป็นผลงานของ [mxhm11cr](https://github.com/mxhm11cr/WSM) และผู้ร่วมพัฒนา WSM-Desktop ดัดแปลงภายใต้ [Apache-2.0](LICENSE) เช่นเดียวกัน ดู [NOTICE](NOTICE) และ [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) โครงการนี้ไม่เกี่ยวข้องกับ Apple หรือ Microsoft
