# 联机房间服务器

一台服务器可以同时运行多个独立房间。每局有 2–4 个席位，服务器为每局启动一个 C++ 规则进程。其他玩家只需用浏览器访问游戏地址。Python 网关使用标准库，桌面窗口使用 Tkinter。

## 用 Windows 便携包启动

保持启动程序、deck_coop_engine.exe 和 web 文件夹在同一级目录。双击启动程序，选择连接方式，点击“启动服务并打开游戏”。在游戏页填写名字、创建房间，分享加入地址、房间码和可选口令。房主等 2–4 人在线后开局。

| 连接方式 | 操作 | 队友如何加入 |
| --- | --- | --- |
| 仅本机测试 | 默认绑定 127.0.0.1 | 在同一台机器的独立浏览器标签中访问地址，使用不同名字加入 |
| 可信局域网 | 选择队友能到达的本机内网地址 | 访问窗口显示的 HTTP 地址。明文连接仅用于可信网络 |
| 互联网 HTTPS | 输入证书上的域名，选择 PEM 证书链和私钥。此模式监听所有 IPv4 网卡 | 使用窗口显示的 HTTPS 地址。须已有可到达的服务器、域名解析和允许访问的端口 |

用新的标签页输入加入地址，避免直接复制已经登录的标签页时连同原座位一起复制。浏览器刷新后可继续原席位。离开对局后保留的座位凭证只存在当前标签的会话存储中。请勿把凭证发给队友。

服务运行期间请保持窗口打开。停止服务或关闭窗口会结束这台服务器上的全部对局。房间只保存于内存。桌面窗口不修改防火墙、证书信任、路由器或 DNS。家庭网络若没有公网入口，需要使用已有公网服务器或可到达的 HTTPS 反向代理。

## 从源码启动

在项目根目录使用 Python 3.9 或更高版本和支持 C++17 的编译器。以下命令以单配置生成器为例。多配置生成器请使用 Release 子目录中的可执行文件。Linux 运行文件名省略 .exe。

~~~powershell
cmake -S . -B out/coop/build -DDECK_BUILD_GAME=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build out/coop/build --config Release --target deck_coop_engine
python coop/server/gateway.py --engine out/coop/build/deck_coop_engine.exe
~~~

默认入口为 http://127.0.0.1:8765/ 。桌面启动程序也支持相同的命令行参数。无参数运行 launcher.py 时，窗口会在 coop/ 或打包后程序的同级目录查找 web/ 与 deck_coop_engine.exe。

### 已有 HTTPS 反向代理

让代理将站点根目录及 /api/ 一起转发至下列本机端口。将示例域名换成浏览器实际访问的来源，使用非默认端口时一并填写。保留浏览器的 Origin 请求头，关闭 /api/ 的响应缓存。多实例部署需将同一房间的访问固定到同一个网关实例。

~~~powershell
python coop/server/gateway.py --engine out/coop/build/deck_coop_engine.exe --bind 127.0.0.1 --port 8765 --origin https://play.example.org
~~~

### 已有证书的 HTTPS 直连

~~~powershell
python coop/server/gateway.py --engine out/coop/build/deck_coop_engine.exe --bind 0.0.0.0 --port 8765 --cert /path/to/fullchain.pem --key /path/to/privkey.pem
~~~

证书与私钥请放在 web/ 以外的受控目录。直连使用证书域名，例如 https://play.example.org:8765/ 。公开长期运营建议在网关前配置已有反向代理，管理 TLS、连接限制和请求超时。默认最多 64 个房间，可用 --max-rooms 调整。端口参数控制服务器的监听端口，连接前还需确认队友网络可到达该地址。

## 协作规则与掉线

- 队友对下一站投票，票齐后由服务器决定一个共同目的地。多数票通过，平票按席位顺序打破。跨区只扣一次队伍行动力。
- 每人有独立手牌、能量、血量和库存。战斗中可以同时操作，服务器逐条检查目标与费用，活跃队员都结束回合后才推进敌方阶段。战利品由各人独立选择。每多一位玩家，敌方生命增加基础值的 80%，取整时向上取整，力量增加 1 点。每轮按敌人序号与回合轮换首选目标，跳过倒地者。
- 连续 15 秒没有心跳时标记离线，原房主断线后由靠前的在线席位接任。房主可以代离线席位做一步合法操作，例如跟随路线投票、出牌或处理个人选项。原凭证重新上线后恢复控制。
- 开局前主动退出会释放席位。未开局的离线席位最多保留 120 秒。开局后座位固定，禁止新成员替换已有玩家。房间全部成员停止心跳 30 分钟后清理。
- 网关只向每位玩家返回本人的详细状态。每个席位单独维护请求序号。相同动作和序号的最后一次成功请求可以重传，重复发送不会重复扣费。规则进程还会校验该席位的动作凭据，阻止上一手牌或上一阶段的旧输入。
- 规则子进程异常中止后，请刷新再重试。网关将用开局参数和已成功提交的命令重建局面，核对全部席位的结果再接收新操作。关闭网关、丢失座位凭证或切换游戏版本不在这种恢复范围内。

## 第一章四人演示

1. 以四个不同名字加入同一房间，房主选择第一章，种子填 42。
2. 四人都投票到“征粮哨卡与干草车”。全队行动力从 10 变为 9。任一队员点击“挑战守军”。
3. 四人各对首个敌人烬鳞劫掠者打出一张“打击”。当四次操作全部确认后，敌人生命从 72 变为 48，个人能量各消耗 1 点。
4. 不再出其他牌，依次点“结束回合”。前三人结束后敌方仍等待。最后一人结束后，P1 和 P2 的生命分别变为 72 和 73，P3 和 P4 保持 80。

## 接口和验证

所有接口使用同源 POST 和 application/json。除创建、加入外，携带 code 及 token。也可将 token 改放 Authorization 请求头并使用 Bearer 方案。

| 路径 | 其他请求字段 | 作用 |
| --- | --- | --- |
| /api/create | name、可选 password | 创建房间并成为房主 |
| /api/join | code、name、可选 password | 按房间码加入 |
| /api/start | 可选 seed、chapter | 房主开局。章节为 1、2 或 3，默认第 1 章 |
| /api/state | 可选 since | 查询本席位快照并更新心跳。since 等于当前 revision 时只返回未变更标记 |
| /api/act | seq、action | 使用当前 nextSeq 和 game.ticket。action 包含 kind、ticket 和可选的 index、target、ally |
| /api/auto | seq、seat | 房主为离线席位代行一步 |
| /api/leave | 无 | 主动离开 |

kind 支持 move、interact、play、potion、end、choice。发起人由凭证确定。席位编号从 0 开始。成功快照含 code、token、seat、host、players、started、nextSeq、revision、game，失败返回 ok=false、reason、error。房间 revision 覆盖在线状态和席位变更，game.revision 只记录规则动作。

真实引擎回环测试会短暂监听本机随机端口，结束后自动关闭。测试覆盖房间隔离、口令校验、容量和权限、同源限制、并发投票和出牌、重复请求、掉线代行、重连及进程重建。

~~~powershell
python coop/server/test_gateway.py out/coop/build/deck_coop_engine.exe -v
~~~
