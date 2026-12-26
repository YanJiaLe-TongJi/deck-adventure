"""Desktop co-op server launcher. Any command-line argument selects the gateway CLI."""

import ipaddress
from pathlib import Path
import socket
import ssl
import sys
import threading
import webbrowser

if __package__:
    from . import gateway
else:
    import gateway


def lan_addresses():
    ranges = [ipaddress.ip_network(cidr) for cidr in
              ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16", "100.64.0.0/10")]
    try:
        found = socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET, socket.SOCK_STREAM)
    except OSError:
        return []
    return sorted({info[-1][0] for info in found
                   if any(ipaddress.ip_address(info[-1][0]) in network for network in ranges)})


def local_server(mode, address, port, domain="", cert="", key="", engine=gateway.ENGINE,
                 web=gateway.WEB):
    if not Path(engine).is_file():
        raise ValueError("找不到 deck_coop_engine.exe，请检查联机包是否完整。")
    if not (Path(web) / "index.html").is_file():
        raise ValueError("找不到 web/index.html，请检查联机包是否完整。")
    if not port.isdecimal() or len(port) > 5 or not 1 <= int(port) <= 65535:
        raise ValueError("端口应为 1 到 65535 之间的整数。")
    port = int(port)
    tls = None
    if mode == "local":
        host = address = "127.0.0.1"
    elif mode == "lan":
        if address not in lan_addresses():
            raise ValueError("未找到所选内网地址。请连接局域网后重新打开本窗口。")
        host = address
    elif mode == "https":
        if not cert or not key:
            raise ValueError("请同时选择证书链与私钥文件。")
        address = "0.0.0.0"
        try:
            _, host, _ = gateway.origin("https://" + domain)
            if host != domain.lower() or ":" in domain:
                raise ValueError
        except ValueError:
            raise ValueError("请输入证书对应的域名或 IPv4 地址，不含协议、端口和路径。") from None
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.minimum_version = ssl.TLSVersion.TLSv1_2

        def protected():
            # Never let OpenSSL pause on a hidden console.
            raise ValueError("该私钥需要口令。请改用支持受保护私钥的 HTTPS 反向代理。")

        tls.load_cert_chain(cert, key, password=protected)
    else:
        raise ValueError("未知的启动模式。")
    url = f"{'https' if tls else 'http'}://{host}:{port}/"
    rooms = gateway.Rooms([str(Path(engine).resolve())])
    return gateway.Server((address, port), rooms, web, tls), url


class Launcher:
    def __init__(self, window):
        import tkinter as tk
        from tkinter import ttk

        self.window = window
        self.server = None
        self.stopping = False
        self.quit_after_stop = False
        self.addresses = lan_addresses()
        self.mode = tk.StringVar(value="local")
        self.address = tk.StringVar(value=self.addresses[0] if self.addresses else "")
        self.port = tk.StringVar(value="8765")
        self.domain, self.cert, self.key = [tk.StringVar() for _ in range(3)]
        self.url = tk.StringVar()
        self.status = tk.StringVar(value="未启动")
        self.note = tk.StringVar()
        self.feedback = tk.StringVar()
        self.inputs = []
        self.readonly = []
        bg, fg, quiet, accent = "#f2f6fa", "#1c354a", "#4e6577", "#365f82"
        ui = "Microsoft YaHei UI"
        window.title("卡组构筑冒险 · 联机服务器")
        window.configure(bg=bg)
        window.columnconfigure(0, weight=1)
        window.protocol("WM_DELETE_WINDOW", self.close)
        style = ttk.Style(window)
        style.theme_use("clam")
        style.configure(".", font=(ui, 10), background=bg, foreground=fg)
        style.configure("Title.TLabel", font=(ui, 17, "bold"))
        style.configure("Status.TLabel", font=(ui, 10, "bold"), foreground=accent)
        style.configure("Muted.TLabel", foreground=quiet)
        style.configure("TEntry", padding=6, bordercolor="#c8d8e5", lightcolor="white",
                        darkcolor="white", fieldbackground="white")
        style.configure("TButton", padding=(13, 7), borderwidth=0, relief="flat",
                        background="#dfeaf3", foreground=fg)
        style.map("TButton", background=[("active", "#cee1f1"), ("disabled", "#e8eef4")])
        style.configure("Action.TButton", background=accent, foreground="white")
        style.map("Action.TButton", background=[("disabled", "#93aabf"), ("active", "#244965")])
        style.configure("TRadiobutton", padding=(0, 4))
        style.map("TRadiobutton", background=[("active", bg)])
        body = ttk.Frame(window, padding=(26, 22))
        body.grid(row=0, column=0, sticky="nsew")
        body.columnconfigure(0, weight=1)
        head = ttk.Frame(body)
        head.grid(row=0, column=0, sticky="ew")
        head.columnconfigure(0, weight=1)
        ttk.Label(head, text="卡组构筑冒险", style="Title.TLabel").grid(row=0, column=0, sticky="w")
        ttk.Label(head, textvariable=self.status, style="Status.TLabel").grid(row=0, column=1)
        ttk.Label(body, text="联机服务器    /    2–4 人合作", style="Muted.TLabel").grid(
            row=1, column=0, sticky="w", pady=(2, 16))
        ttk.Separator(body).grid(row=2, column=0, sticky="ew")
        modes = ttk.Frame(body)
        modes.grid(row=3, column=0, sticky="ew", pady=(15, 4))
        for i, (value, name) in enumerate([
            ("local", "仅本机测试"), ("lan", "可信局域网"), ("https", "互联网 HTTPS")
        ]):
            button = ttk.Radiobutton(modes, text=name, variable=self.mode, value=value,
                                     command=self.update_fields)
            button.grid(row=0, column=i, sticky="w", padx=(0, 26))
            self.inputs.append(button)
        self.note_widget = ttk.Label(body, textvariable=self.note, style="Muted.TLabel",
                                     wraplength=505, justify="left")
        self.note_widget.grid(row=4, column=0, sticky="w", pady=(2, 12))
        config = ttk.Frame(body)
        config.grid(row=5, column=0, sticky="ew")
        config.columnconfigure(1, weight=1)
        self.local_label = ttk.Label(config, text="本机地址")
        self.local_label.grid(row=0, column=0, sticky="w", padx=(0, 13))
        self.loopback = ttk.Label(config, text="127.0.0.1")
        self.lan = ttk.Combobox(config, textvariable=self.address, values=self.addresses, state="readonly")
        self.readonly.append(self.lan)
        self.host_entry = ttk.Entry(config, textvariable=self.domain)
        self.inputs.append(self.host_entry)
        ttk.Label(config, text="端口").grid(row=0, column=2, padx=(18, 8))
        port = ttk.Entry(config, textvariable=self.port, width=7)
        port.grid(row=0, column=3, sticky="e")
        self.inputs.append(port)
        self.files = ttk.Frame(body)
        self.files.columnconfigure(1, weight=1)
        for row, (label, var) in enumerate([("证书链", self.cert), ("私钥", self.key)]):
            ttk.Label(self.files, text=label, width=8).grid(row=row, column=0, sticky="w")
            field = ttk.Entry(self.files, textvariable=var)
            field.grid(row=row, column=1, sticky="ew", pady=3)
            button = ttk.Button(self.files, text="选择文件", command=lambda v=var: self.browse(v))
            button.grid(row=row, column=2, padx=(8, 0))
            self.inputs.extend((button, field))
        self.run_button = ttk.Button(body, text="启动服务并打开游戏", command=self.toggle,
                                     style="Action.TButton")
        self.run_button.grid(row=7, column=0, sticky="ew", pady=(20, 16))
        ttk.Separator(body).grid(row=8, column=0, sticky="ew")
        ttk.Label(body, text="加入地址").grid(row=9, column=0, sticky="w", pady=(14, 5))
        share = ttk.Frame(body)
        share.grid(row=10, column=0, sticky="ew")
        share.columnconfigure(0, weight=1)
        ttk.Entry(share, textvariable=self.url, state="readonly", width=36).grid(
            row=0, column=0, sticky="ew")
        self.copy_button = ttk.Button(share, text="复制", command=self.copy, state="disabled")
        self.copy_button.grid(row=0, column=1, padx=7)
        self.open_button = ttk.Button(share, text="打开游戏", command=self.open, state="disabled")
        self.open_button.grid(row=0, column=2)
        ttk.Label(body, textvariable=self.feedback, style="Muted.TLabel", wraplength=505).grid(
            row=11, column=0, sticky="w", pady=(9, 0))
        self.update_fields()
        window.update_idletasks()
        wrap = max(450, share.winfo_reqwidth(), modes.winfo_reqwidth())
        self.note_widget.configure(wraplength=wrap)
        window.minsize(window.winfo_reqwidth(), window.winfo_reqheight())
        window.resizable(True, False)

    def update_fields(self):
        mode = self.mode.get()
        self.loopback.grid_remove()
        self.lan.grid_remove()
        self.host_entry.grid_remove()
        self.files.grid_remove()
        if mode == "local":
            self.note.set("只有这台电脑可以加入。打开多个独立浏览器标签即可测试多人对局。")
            self.local_label.configure(text="本机地址")
            field = self.loopback
        elif mode == "lan":
            self.note.set("只监听所选内网地址。HTTP 使用明文，请仅在可信网络使用。"
                          if self.addresses else "找不到内网地址，请检查网络连接。")
            self.local_label.configure(text="内网地址")
            field = self.lan
        else:
            self.note.set("监听全部 IPv4 网卡。请使用已有证书和可达域名，并确认服务器端口已对队友开放。")
            self.local_label.configure(text="证书域名")
            field = self.host_entry
            self.files.grid(row=6, column=0, sticky="ew", pady=(7, 0))
        field.grid(row=0, column=1, sticky="ew")
        self.feedback.set("启动后请保持此窗口打开。关闭窗口会结束所有房间。")
        self.window.geometry("")

    def browse(self, var):
        from tkinter import filedialog
        filename = filedialog.askopenfilename(parent=self.window, title="选择 PEM 文件",
                                             filetypes=[("PEM", "*.pem *.crt *.key"), ("所有文件", "*")])
        if filename:
            var.set(filename)

    def copy(self):
        self.window.clipboard_clear()
        self.window.clipboard_append(self.url.get())
        self.feedback.set("地址已复制。创建房间后，把房间码和地址一并发给队友。")

    def open(self):
        webbrowser.open_new_tab(self.url.get())

    def ui(self, running):
        for widget in self.inputs:
            widget.configure(state="disabled" if running else "normal")
        for widget in self.readonly:
            widget.configure(state="disabled" if running else "readonly")
        for widget in (self.copy_button, self.open_button):
            widget.configure(state="normal" if running else "disabled")
        self.run_button.configure(text="停止服务" if running else "启动服务并打开游戏", state="normal")
        self.status.set("运行中" if running else "未启动")

    def toggle(self):
        if self.stopping:
            return
        if self.server is not None:
            self.stop()
            return
        try:
            self.server, url = local_server(
                self.mode.get(), self.address.get(), self.port.get().strip(), self.domain.get().strip(),
                self.cert.get().strip(), self.key.get().strip()
            )
        except (ValueError, OSError) as exc:
            self.feedback.set("端口已占用，请更换端口。" if getattr(exc, "errno", 0) in (98, 10048, 48)
                              else "启动失败  " + str(exc))
            return
        threading.Thread(target=self.server.serve_forever, args=(0.12,), daemon=True).start()
        self.url.set(url)
        self.ui(True)
        self.feedback.set("请在游戏中创建房间。停止服务会结束所有房间。")
        self.open()

    def stop(self):
        if self.stopping or not self.server:
            return
        self.stopping = True
        self.status.set("正在停止")
        for widget in (self.run_button, self.copy_button, self.open_button):
            widget.configure(state="disabled")

        def drain():
            self.server.shutdown()
            self.server.server_close()

        stopping = threading.Thread(target=drain, daemon=True)
        stopping.start()

        def complete():
            if stopping.is_alive():
                self.window.after(60, complete)
            elif self.quit_after_stop:
                self.window.destroy()
            else:
                self.server = None
                self.stopping = False
                self.url.set("")
                self.ui(False)
                self.feedback.set("服务已停止。")

        complete()

    def close(self):
        if self.server:
            self.quit_after_stop = True
            self.stop()
        else:
            self.window.destroy()


def main():
    if len(sys.argv) > 1:
        gateway.main()
        return
    import tkinter as tk
    window = tk.Tk()
    Launcher(window)
    window.mainloop()


if __name__ == "__main__":
    main()
