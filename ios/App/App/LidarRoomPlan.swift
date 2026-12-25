import UIKit
import AVFoundation
import RoomPlan
import simd
import Capacitor

/// Main storyboard uses this subclass to register the local native plugin.
final class CADBridgeViewController: CAPBridgeViewController {
    override func capacitorDidLoad() {
        bridge?.registerPluginInstance(CADRoomPlanPlugin())
    }
}

@objc(CADRoomPlanPlugin)
public final class CADRoomPlanPlugin: CAPPlugin, CAPBridgedPlugin {
    public let identifier = "CADRoomPlanPlugin"
    public let jsName = "CADRoomPlan"
    public let pluginMethods: [CAPPluginMethod] = [
        CAPPluginMethod(name: "isSupported", returnType: CAPPluginReturnPromise),
        CAPPluginMethod(name: "scanRoom", returnType: CAPPluginReturnPromise)
    ]
    private var isScanning = false

    @objc func isSupported(_ call: CAPPluginCall) {
        DispatchQueue.main.async {
            if #available(iOS 16.0, *), RoomCaptureSession.isSupported {
                call.resolve(["supported": true])
            } else {
                call.resolve(["supported": false, "reason": "需要支持 LiDAR 的 iPhone/iPad 与 iOS/iPadOS 16 或以上。"])
            }
        }
    }

    @objc func scanRoom(_ call: CAPPluginCall) {
        DispatchQueue.main.async {
            guard #available(iOS 16.0, *), RoomCaptureSession.isSupported else {
                call.reject("此设备不支持 Apple RoomPlan / LiDAR。", "UNSUPPORTED")
                return
            }
            guard !self.isScanning else { call.reject("扫描已在进行中。", "BUSY"); return }
            self.isScanning = true
            let proceed: (Bool) -> Void = { allowed in
                DispatchQueue.main.async {
                    guard allowed else {
                        self.isScanning = false
                        call.reject("请在设置中允许尺间使用相机。", "CAMERA_DENIED")
                        return
                    }
                    guard let host = self.bridge?.viewController,
                          host.viewIfLoaded?.window != nil, host.presentedViewController == nil else {
                        self.isScanning = false
                        call.reject("当前无法打开扫描界面，请稍后重试。", "NO_VIEW")
                        return
                    }
                    let scanner = CADRoomScannerController { result in
                        self.isScanning = false
                        switch result {
                        case .cancelled: call.resolve(["cancelled": true])
                        case .failure(let message): call.reject(message, "SCAN_FAILED")
                        case .success(let data): call.resolve(data)
                        }
                    }
                    scanner.modalPresentationStyle = .fullScreen
                    host.present(scanner, animated: true)
                }
            }
            switch AVCaptureDevice.authorizationStatus(for: .video) {
            case .authorized: proceed(true)
            case .notDetermined: AVCaptureDevice.requestAccess(for: .video, completionHandler: proceed)
            default: proceed(false)
            }
        }
    }
}

@available(iOS 16.0, *)
private final class CADRoomScannerController: UIViewController, RoomCaptureViewDelegate {
    enum Outcome { case cancelled, failure(String), success([String: Any]) }
    private let completion: (Outcome) -> Void
    private let capture = RoomCaptureView(frame: .zero)
    private let action = UIButton(type: .system)
    private let status = UILabel()
    private var started = false
    private var running = false
    private var resolved = false
    private var processed: CapturedRoom?
    init(completion: @escaping (Outcome) -> Void) {
        self.completion = completion
        super.init(nibName: nil, bundle: nil)
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) unavailable") }

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .black
        capture.translatesAutoresizingMaskIntoConstraints = false
        capture.delegate = self
        view.addSubview(capture)
        NSLayoutConstraint.activate([
            capture.leadingAnchor.constraint(equalTo: view.leadingAnchor), capture.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            capture.topAnchor.constraint(equalTo: view.topAnchor), capture.bottomAnchor.constraint(equalTo: view.bottomAnchor)
        ])
        let panel = UIVisualEffectView(effect: UIBlurEffect(style: .systemThickMaterial))
        panel.layer.cornerRadius = 18; panel.clipsToBounds = true; panel.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(panel)
        let cancel = UIButton(type: .system)
        cancel.setTitle("取消", for: .normal); cancel.addTarget(self, action: #selector(cancelScan), for: .touchUpInside)
        action.setTitle("结束扫描", for: .normal); action.titleLabel?.font = .boldSystemFont(ofSize: 17)
        action.addTarget(self, action: #selector(actionPressed), for: .touchUpInside)
        status.text = "缓慢移动设备，扫描房间四周、墙角、门窗。"
        status.font = .systemFont(ofSize: 14); status.numberOfLines = 0; status.textAlignment = .center
        let buttons = UIStackView(arrangedSubviews: [cancel, action]); buttons.axis = .horizontal; buttons.distribution = .fillEqually
        let stack = UIStackView(arrangedSubviews: [status, buttons]); stack.axis = .vertical; stack.spacing = 12
        stack.translatesAutoresizingMaskIntoConstraints = false; panel.contentView.addSubview(stack)
        NSLayoutConstraint.activate([
            panel.leadingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.leadingAnchor, constant: 16),
            panel.trailingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.trailingAnchor, constant: -16),
            panel.bottomAnchor.constraint(equalTo: view.safeAreaLayoutGuide.bottomAnchor, constant: -12),
            stack.leadingAnchor.constraint(equalTo: panel.contentView.leadingAnchor, constant: 16),
            stack.trailingAnchor.constraint(equalTo: panel.contentView.trailingAnchor, constant: -16),
            stack.topAnchor.constraint(equalTo: panel.contentView.topAnchor, constant: 14),
            stack.bottomAnchor.constraint(equalTo: panel.contentView.bottomAnchor, constant: -12),
            buttons.heightAnchor.constraint(greaterThanOrEqualToConstant: 44)
        ])
        NotificationCenter.default.addObserver(self, selector: #selector(interrupted), name: UIApplication.didEnterBackgroundNotification, object: nil)
    }
    override func viewDidAppear(_ animated: Bool) {
        super.viewDidAppear(animated)
        if !started && !resolved {
            started = true; running = true
            var config = RoomCaptureSession.Configuration()
            config.isCoachingEnabled = true
            capture.captureSession.run(configuration: config)
        }
    }
    deinit { NotificationCenter.default.removeObserver(self) }

    @objc private func actionPressed() {
        guard !resolved else { return }
        if let room = processed {
            let data = Self.payload(room)
            guard let surfaces = data["surfaces"] as? [[String: Any]], !surfaces.isEmpty else {
                finish(.failure("未识别到可导入的墙体或门窗，请重新扫描。")); return
            }
            finish(.success(data))
        } else if running {
            running = false; action.isEnabled = false
            status.text = "正在处理扫描结果，请稍候…"
            capture.captureSession.stop()
        }
    }
    @objc private func cancelScan() { finish(.cancelled) }
    @objc private func interrupted() { finish(.cancelled) }
    private func finish(_ outcome: Outcome) {
        guard !resolved else { return }
        resolved = true
        capture.delegate = nil
        if running { running = false; capture.captureSession.stop() }
        dismiss(animated: true) { self.completion(outcome) }
    }

    func captureView(shouldPresent roomDataForProcessing: CapturedRoomData, error: Error?) -> Bool {
        if let error = error {
            DispatchQueue.main.async { self.finish(.failure(error.localizedDescription)) }
            return false
        }
        return !resolved
    }
    func captureView(didPresent processedResult: CapturedRoom, error: Error?) {
        DispatchQueue.main.async {
            guard !self.resolved else { return }
            self.running = false
            if let error = error { self.finish(.failure(error.localizedDescription)); return }
            self.processed = processedResult
            self.status.text = "已识别 \(processedResult.walls.count) 面墙、\(processedResult.doors.count) 扇门、\(processedResult.windows.count) 扇窗。确认后导入为新图纸。"
            self.action.setTitle("导入 CAD", for: .normal); self.action.isEnabled = true
        }
    }

    /// Surface-local X is horizontal length; RoomPlan world is in metres.
    /// Project AR world X/-Z into 2D CAD X/Y in millimetres. North is NOT inferred.
    private static func payload(_ room: CapturedRoom) -> [String: Any] {
        func point(_ v: SIMD4<Float>) -> [String: Double] {
            ["x": Double(v.x) * 1000.0, "y": -Double(v.z) * 1000.0]
        }
        func surface(_ s: CapturedRoom.Surface, _ type: String) -> [String: Any]? {
            let half = s.dimensions.x * 0.5
            let a = s.transform * SIMD4<Float>(-half, 0, 0, 1)
            let b = s.transform * SIMD4<Float>(half, 0, 0, 1)
            guard a.x.isFinite, a.z.isFinite, b.x.isFinite, b.z.isFinite,
                  s.dimensions.y.isFinite, half > 0 else { return nil }
            return ["id": s.identifier.uuidString, "type": type, "a": point(a), "b": point(b),
                    "heightMM": Double(s.dimensions.y) * 1000.0,
                    "confidence": String(describing: s.confidence)]
        }
        let surfaces = room.walls.compactMap { surface($0, "wall") } +
                       room.doors.compactMap { surface($0, "door") } +
                       room.windows.compactMap { surface($0, "window") } +
                       room.openings.compactMap { surface($0, "opening") }
        return ["schema": "chijian-roomplan-v1", "units": "mm", "source": "apple-roomplan",
                "capturedAt": ISO8601DateFormatter().string(from: Date()), "surfaces": surfaces]
    }
}
