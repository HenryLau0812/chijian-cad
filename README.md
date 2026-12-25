# 尺间 Laser CAD — iPhone LiDAR + 蓝牙 CAD + L1 开发预览

## 交付内容

- `src/index.html`：完全离线的单文件绘图原型。用桌面 Chrome/Edge 打开即可绘图，不需要安装依赖；移动浏览器能否直接打开本地 HTML 取决于系统。`npm run serve` 可通过 localhost 打开。
- `src/native.js`：Capacitor 原生桥接。BLE 使用 `@capacitor-community/bluetooth-le`，项目保存在设备私有文件（浏览器模式使用 localStorage），导出使用 Filesystem + Share。
- `android/` 和 `ios/`：已经生成并同步的双平台工程。包括蓝牙权限、文件分享、照片权限配置。需本地原生开发工具编译签名。
- `dist/`：构建后的 Web 资源和原生桥接 bundle；`package-lock.json` 锁定 npm 依赖。未附 node_modules，运行 npm ci 即可恢复依赖。
- `tests/`：浏览器回归测试和模拟 BLE 适配器测试。非真机射频测试。
- `examples/`：测试导出的样例 DXF、项目 JSON 和 RoomPlan 示例（均为虚构测试数据）。

## iPhone LiDAR（v0.2）

原生 iOS APP 使用 Apple RoomPlan（iOS 16+ 且设备含 LiDAR）。通过 `RoomCaptureSession.isSupported` 检查设备，在用户同意相机权限后进入扫描界面。点击结束扫描，等待 Apple 处理并预览结果，再选择导入 CAD；取消不会修改项目。扫描与 CAD 数据均在本地处理，不上传相机画面或户型。

- 原生桥接位于 `ios/App/App/LidarRoomPlan.swift`，由 storyboard 的 `CADBridgeViewController` 注册；相机权限说明已配置。iOS14/15 仍可使用其他绘图功能，LiDAR 按钮会提示不支持。需要 Xcode 与有 LiDAR 的实体设备，模拟器无法实扫。
- RoomPlan 的墙体、门、窗口、开口按世界坐标 X / -Z（米转毫米）投影成可编辑 CAD 图元，保留原始端点、识别置信度及高度。扫描墙体为内表面线；实际墙厚和门的开启方向不能从此原型推断，导出不虚构墙厚或门扇圆弧。曲面近似为直线，不自动识别柱/家具，不合并或配准多次扫描。
- 每次扫描创建新独立图纸，不覆盖或强行拼接现有楼层。只有墙端点在容差内（默认 100 mm、最大 150 mm），形成唯一、简单、闭合的单个轮廓，才吸附端点并计算估算面积/中心；原始坐标仍保留。否则原图保留、不补墙、不开面积。不同房间应分别扫描，或用手工绘图校正。北向/房屋向仍需手工实测。
- 网页/Android 不支持 iPhone 原生扫描，但可导入 `chijian-roomplan-v1` JSON、导出原始扫描数据或运行标明“模拟”的示例（`examples/roomplan-sample.json`）。HTTPS 网页不能绕过 iOS 原生 API 限制。
- 以激光测距仪复核关键尺寸；LiDAR 图纸为实地测量估算，非专业施工精度保证。原生 RoomPlan Swift 代码尚未在 Xcode 或真机完成编译验证；浏览器扫描结果转换用模拟数据测试。

## 尺间 L1 Rev A-CN 国内采购硬件开发包

[完整开发方案](hardware/chijian-l1/README.md) · [采购清单](hardware/chijian-l1/BOM.csv) · [接线图](hardware/chijian-l1/wiring.svg) · [固件](hardware/chijian-l1/chijian-l1.ino) · [上盖 STL](hardware/chijian-l1/enclosure/L1_RevA_lid.stl) · [底壳 STL](hardware/chijian-l1/enclosure/L1_RevA_tray.stl)。

乐鑫 ESP32-C3 + 国内销售的 LIS3DH/SSD1306 模组 + MP1584EN 与微雪电平板，5000条脱机测量记录；BOM 含国内采购渠道与人民币参考预算；预留 JRT M8xx 40m UART 驱动，默认关闭真实激光指令，只有厂家协议和安全验收后启用。CAD 蓝牙面板「连接尺间 L1」过滤专用服务并自动订阅、支持重连、补传、去重、CSV与斜距/水平距绘图；模拟或历史记录不自动画线。内置的是电子倾角而非磁罗盘。C++/JS协议测试与STL数字封闭网格验证通过；Arduino编译见 Actions，实物与 iOS/Android 真机尚未验证。

## GitHub Pages

网页资源位于 `docs/index.html`，`npm run build` 自动同步。仓库 Settings → Pages → Source: Deploy from a branch → Branch: main，文件夹选择 `/docs`。网页体验不等于 iOS APP，不调用原生 LiDAR。原生安装依然需编译/签名。

## 立即体验

用浏览器打开 `src/index.html`。点击“新建示例项目”可看到 6.5 × 5.3 m 住宅。新建项目后选择“墙体”或“线段”，输入长度（毫米），选择方向并点击“绘制”。比如右 4000、上 3000、左 4000，最后点“闭合边界”，系统添加 3000 mm 的闭合边，面积为 12 m²。

- 角度采用数学坐标：右 0°、上 90°、左 180°、下 270°。按“↷”顺时针旋转 90°。
- 墙体由量测中心线和指定墙厚生成；闭合边界以所画边的几何位置计算（不是自动知道墙内净面积）。独立门、窗、柱不会自动切割墙体。用“锚点”工具点选放置位置，再选择门、窗或柱。
- 可选中图元并修改长度。连续边界其后线段随动；修改已闭合边界成员后面积失效，须重新闭合。支持撤销。
- 当前楼层只保存一个用于面积/中心点计算的闭合边界；可绘制其他独立线条。再次闭合另一条边界会替换面积统计对象。暂不支持自动房间识别、孔洞、布尔墙体合并、多区域总面积。
- 使用“方位与风水”手动填写图纸北向和房屋朝向（相对北向顺时针）。后天八卦、二十四山为可视化叠加；中心是有面积的简单闭合多边形几何质心。磁北/真北应保持一致；本软件不自动校准罗盘、不作风水吉凶判断。
- 可点击“照片”选定测量点并上传图片；图片被缩小至最大边 1200 像素，并与图纸坐标关联。照片标记在 DXF/PDF 中编号，原始关联照片在项目 JSON 内。
- 支持多个项目、多楼层、离线保存、JSON 导入导出。浏览器存储有大小限制；导入会替换现有项目，务必先备份。原生持久文件亦建议定期备份，卸载应用会丢失私有数据。
- DXF 是毫米模型空间、AutoCAD R2000 格式；墙门窗柱为可编辑几何图元，尺寸写为 TEXT（非关联 DIMENSION）。风水图层也导出为可编辑圆/线/文字。PDF 为高分辨率 A4 横向图纸预览，图像型而非可编辑矢量 PDF；不是固定工程打印比例。导出当前楼层。

## 振兵 BLE 调试步骤（必须真机确认）

振兵服务 UUID、特征值及报文协议均未确认。没有内置假定振兵编号/协议。正式使用前需厂商协议或设备日志。

1. 关闭家易量等应用的连接，测距仪开启蓝牙。进入“蓝牙”面板。原生版本扫描附近 BLE，选择自己的设备，并发现服务。网页只支持有 Web Bluetooth 的浏览器，且需提前填写允许访问的 Service UUID；iOS Safari 没有原生 Web Bluetooth。
2. 在服务列表选择具有 `notify` 或 `indicate` 属性的特征值，点击“订阅通知”。按测距仪实体测量按钮，查看通知日志。至少记录五次不同测量距离与对应原始 HEX、UUID，单位（mm/m）及是否分包。日志可导出 TXT。
3. 首次默认只记录原始报文，不会自动解释。若数据证实是纯文本，则选择 mm/m；若是二进制，选择 uint16/uint32/float32 大小端、字节偏移和乘数；可用正则第一捕获组提取文本距离。当前解析器处理单条通知，未知帧、分包、校验码、设备命令需要定制适配。
4. 在“手动测试”填入 HEX `33 33 35 30`，选择文本 mm，解析应为 3350 mm；测试输入明确标记为测试，不自动绘图。只有经核对后勾选“已核对真实测距数据”，真实订阅通知才会更新长度。选择“接收测量后自动绘制”可沿指定方向画线。
5. 若断开，前台会指数退避重连（最多 8 次），成功后重新订阅。主动断开会停止重连。并未实现后台长期保持连接或应用重启自动连接。
6. 若设备需要写指令，可在知道厂家安全命令后选择具备 write 属性的特征值，输入 HEX 并确认发送。未经验证不要随机写值或使用 DFU。当前没有远程启动激光命令。

## 原生安装构建

本工程使用 Capacitor 而非 Flutter：共享纯 HTML/JS 绘图与数据层，同时通过原生 BLE 插件支持 iOS/Android。这便于无网络电脑立即运行测试。此版本已构建 Web 资源、生成双平台工程并通过 `cap sync`，但当前环境没有 Xcode 或 Android SDK，未编译 APK/IPA，未完成代码签名及手机真机测试。需要有开发环境的电脑完成以下步骤。

### Android（Windows/macOS/Linux）

1. 安装 Node.js 20+、Android Studio、JDK 21（按 Android Gradle 插件要求），Android SDK Platform 35。打开命令行，进入本目录。
2. 执行：

```sh
npm ci
npm run native:android
npx cap open android
```

3. Android Studio 中等待 Gradle Sync，连接开启 USB 调试的手机，Run。
4. 在 IDE 选择 Build APK，或命令 `cd android && ./gradlew assembleDebug`（Windows 用 `gradlew.bat assembleDebug`），成功后 debug APK 位于 `android/app/build/outputs/apk/debug/app-debug.apk`。目标 SDK 35，min SDK 23。系统版本不同导致权限请求不同。扫描不请求定位用途，不使用扫描数据推断位置。

### iOS / iPadOS（需要 Mac）

1. 安装 Node.js 20+、Xcode、CocoaPods。进入项目目录：

```sh
npm ci
npm run native:ios
npx cap open ios
```

2. Xcode 中选择 App target，Signing & Capabilities 选择自己的 Apple 开发 Team，并按需要修改唯一 Bundle Identifier `com.chijian.lasercad`。
3. 用 USB 或无线调试连接实体 iPhone，选择设备，点击 Run，授权 Bluetooth。模拟器不能代替实际测距仪连接测试。
4. 调试安装与持续有效期受 Apple 签名和账号类型限制；TestFlight 或 App Store 发布还需按 Apple 要求配置账户、审核和签名。

## 复测

安装 Playwright 与 Chromium 后运行：

```sh
# 如果已有 Chromium，替换此路径；也可以在测试文件设置为电脑本地浏览器路径
CHROMIUM=/path/to/chromium node tests/browser-test.cjs
CHROMIUM=/path/to/chromium node tests/ble-mock-test.cjs
```

本次实际结果：浏览器回归通过；合成 BLE 扫描、连接、发现服务、订阅、校验门槛、连续自动绘制、前台断线重连、重新订阅和主动断开通过。测试 DXF 由 ezdxf 读取，版本 AC1015、单位 4（毫米）、零审计错误与修复；PDF 由 PyMuPDF 打开为 A4 横向单页。原生包编译、权限请求、文件分享、照片系统选择器、振兵真机均待实测。

参考文档：
- Capacitor BLE: https://github.com/capacitor-community/bluetooth-le
- iOS permissions: https://capacitorjs.com/docs/ios/configuration
- Apple Core Bluetooth: https://developer.apple.com/documentation/corebluetooth
- Web Bluetooth: https://developer.mozilla.org/en-US/docs/Web/API/Web_Bluetooth_API
