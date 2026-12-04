# AFM — Ghi chú thảo luận về invariant và thẩm quyền cấp quyền

- Cập nhật: **2026-12-04**.
- Trạng thái: **Đang thảo luận; chưa phải đặc tả triển khai**.
- Liên quan: [RFC 0046](../../RFC/0046-engine-integrity-and-automatic-fault-management.md),
  AFM-Q01/Q02/Q05/Q06/Q07/Q08/Q10 và
  [AFM-01 trong gap register](../project/quality-audit.md).
- Phạm vi phiên này: bàn thiết kế và ghi chép; **chưa code, chưa chạy thử nghiệm runtime**.

> **Làm rõ của maintainer, 2026-12-04 — ưu tiên hơn các đề xuất bên dưới:** Node
> đại diện máy; mesh là phạm vi hợp tác có định danh và ngữ cảnh certificate/năng
> lực riêng. Không thêm App/User Ownership hay IAM vào R0. Tuy nhiên, "job thuộc
> Node khởi tạo" chưa phải định nghĩa đầy đủ cho đối tượng thực thi phân tán:
> phải truy nguyên Mesh Certificate, intent/contract/plan, quyền, input/output,
> điểm và đồng thuận theo discussion/RFC/SPEC cũ và code. Log/audit không mặc
> nhiên là commit toàn mạng. **Tạm dừng dùng các schema/view R0, TTL và ownership
> record đã tự đề xuất ở mục 6–9 làm cơ sở đặc tả.** Chúng được giữ để truy vết,
> chưa được duyệt; không triển khai theo chúng trước khi hoàn tất đối chiếu.

Đợt truy nguyên được ghi tại [Node, Mesh Certificate và thực thi phân tán](./mesh-execution-source-trace.md).

## Cách sử dụng ghi chú

Trang này giữ các kết luận và đề xuất trong lúc thiết kế chưa đủ chín. Khi một
nhóm quyết định đủ rõ, được maintainer duyệt, mới tổng hợp thành amendment cho
RFC 0046 hoặc RFC liên quan theo [quy trình thiết kế](./process.md). Việc ghi một
đề xuất ở đây không làm nó thành invariant đã được chấp nhận hay tính năng đang có.

RFC 0046 vẫn ở trạng thái Review. Trang này không tự sửa trạng thái các RFC cũ,
không cấp ID capability/opcode, không chốt ABI, format credential hay wire/schema.
Gap register vẫn là nơi quản lý công việc sửa chữa; đây không phải backlog thứ hai.

## 1. Những điều maintainer đã xác nhận

| Mã ghi chú | Kết luận đã xác nhận | Liên quan |
| --- | --- | --- |
| C01 | Invariant quyền phải bao gồm nguồn quyền, chủ thể, thao tác, đối tượng và phạm vi; giữ nguyên bit capability nhưng tráo đối tượng/phạm vi vẫn thuộc vấn đề cần bảo vệ | AFM-Q01 |
| C02 | Authority cũng phải bị ràng buộc; chữ ký hoặc danh tính Authority không làm mọi hành động cấp quyền trở thành hợp lệ | AFM-Q01/Q06 |
| C03 | Phải làm rõ quyền nào được cấp đơn phương, quyền nào cần nhiều bên, đồng thời ràng buộc đối tượng/phạm vi của quyền cấp | AFM-Q01/Q06 |
| C04 | Tiếp tục bàn kỹ trước khi code; ghi trao đổi vào docs, khi đủ rõ mới đưa vào RFC | Quy trình, AFM-Q10 |
| C05 | Node đại diện máy; một máy có thể tham gia nhiều mesh với các ngữ cảnh mesh/certificate riêng. App là nguồn hoạt động để kiểm soát, không phải account/principal ownership bắt buộc của SMO | Làm rõ mô hình, 2026-12-04 |
| C06 | Khả năng kỹ thuật của node không tạo quyền; thực thi phải theo năng lực được cấp trong ngữ cảnh Mesh Certificate liên quan. Quan hệ certificate/session phải trace, không tự đồng nhất | Truy nguyên execution/capability |
| C07 | Ghi log không đồng nghĩa commit toàn mạng. Chỉ xác định các loại trạng thái cần commit/đồng thuận bằng nguồn thiết kế và code; mapping/thông tin mạng là ví dụ cần kiểm tra, chưa phải danh sách đã xác minh | Truy nguyên commit/persistence |
| C08 | Không tự đặt Job ID, field, trạng thái, điểm/cost hay ngưỡng đồng thuận từ một read projection. Phải trace toàn bộ dòng thiết kế và implementation, dùng subagents và ghi docs ngay | Ưu tiên hiện tại |
| C09 | Giá trị kiến trúc nằm ở phân chia năng lực thực thi giữa các máy trong mesh; phục dựng liên kết Job với chuỗi certificate/contract/runtime, không tăng lớp quản lý danh tính không cần thiết | Ý định kiến trúc được nhắc lại |

Các bảng cơ chế bên dưới là **đề xuất để duyệt**. Không suy từ việc đồng ý hướng
chung thành phê duyệt mọi loại quyền, thời hạn, quorum hoặc cơ chế bảo vệ bằng chứng.

## 2. Invariant đầu tiên — bản diễn đạt đang bàn

> Mọi quyền có hiệu lực phải có nguồn cấp hợp lệ do Authority kiểm soát. Trong
> quá trình xử lý yêu cầu, quyền chỉ được giữ nguyên hoặc thu hẹp; mở rộng quyền
> cần một quyết định cấp quyền hợp lệ riêng. Phải bảo toàn chủ thể, mesh, thao tác,
> đối tượng, phạm vi và các điều kiện hiệu lực liên quan.

Đây là ràng buộc ngữ nghĩa, không phải phép so sánh bitset đơn thuần. Quyền đọc A
không trở thành quyền đọc B vì cùng tên `READ`. Quyền thực thi và thẩm quyền cấp
quyền là hai loại khác nhau: không mặc định quyền được cấp phải là tập con quyền
thực thi nghiệp vụ của issuer; phải kiểm tra issuer có **thẩm quyền cấp** đó không.

Một lần cấp mới có thể mở rộng quyền của người nhận nếu quy trình cấp mới hợp lệ.
Điều bị cấm là việc mở rộng ngầm trong bước xử lý, chuyển tiếp, retry, công việc
con hoặc thay đổi đối tượng mà không có căn cứ cấp quyền tương ứng.

## 3. Nguồn quyền và bằng chứng — đề xuất đang bàn

### Nguồn quyền

Nguồn quyền là một chuỗi xác minh: trust anchor của đúng mesh được tiếp nhận hợp
lệ → trạng thái governance được xác minh → thẩm quyền hiện hành của issuer →
grant đúng chủ thể/phạm vi/điều kiện → ràng buộc với phiên và yêu cầu thực tế.

Chữ ký đúng chỉ chứng minh một phần của chuỗi. Nó không tự chứng minh issuer
còn thẩm quyền hoặc grant nằm trong giới hạn được phép. Root/certificate do
caller tự đưa vào, role, reputation, metadata plugin, service đang tồn tại và
một câu trả lời policy `Allow` không tự tạo ra quyền.

Không lấy epoch lớn hơn hay bản ghi mới hơn làm bằng chứng tự đủ. Trạng thái
phải có nguồn hình thành hợp lệ và đáp ứng yêu cầu freshness của profile. Điều
kiện epoch/future-state cụ thể cần đối chiếu, ghi amendment rõ với RFC 0006/0016;
chưa đổi logic hiện tại qua ghi chú này.

### Bằng chứng kích hoạt

Kết luận cần nối được: **khung quyền hợp lệ → chuyển đổi/quyết định thực tế của
engine → mâu thuẫn xác định với invariant**, cùng subject, request và ngữ cảnh
governance/policy có liên quan. Không ghép bằng chứng của hai phiên hay hai trạng
thái khác nhau để tạo ra mâu thuẫn giả.

| Trường hợp | Phân loại đề xuất |
| --- | --- |
| Yêu cầu đọc B nhưng chỉ có quyền đọc A; engine từ chối | Enforcement đúng; không AFM của node nhận |
| Plugin tự khai có quyền nhưng engine không công nhận | Từ chối thông thường |
| Chưa xác minh đủ nguồn/phạm vi quyền | Không cho tác vụ được bảo vệ chạy; chưa kết luận vi phạm |
| Engine đã chấp nhận chuyển đổi được bảo vệ sang quyền/đối tượng ngoài khung hợp lệ, có bằng chứng đủ và đáng tin | Ứng viên kích hoạt AFM của node có ranh giới bị vi phạm |
| Chỉ có log hoặc lời cáo buộc không xác minh được nguồn/ngữ cảnh | Chưa đủ kết luận AFM |

Không cần chờ tác dụng phụ hoàn tất nếu vi phạm đã được xác minh trước đó.
Nhưng việc một yêu cầu xấu đến cửa rồi bị chặn không chứng minh engine vi phạm.
Một grant quá rộng nhưng đúng thẩm quyền và chính sách hiện hành cũng không tự
chứng minh ý đồ xấu; muốn cấm phải định nghĩa giới hạn trước.

Nguồn bằng chứng còn là quyết định mở AFM-Q02: thành phần sửa quyền không được
mặc nhiên có toàn quyền sửa cả căn cứ dùng để kiểm chứng nó. Hai trường trong
cùng object mutable, hash của log, hoặc chữ ký cho lời cáo buộc của chính plugin
không tự tạo sự độc lập. Chưa chọn isolation, TCB hay cơ chế chứng thực cụ thể.

## 4. Luật nền và cấu hình governance — khung đề xuất

"Cứng" áp dụng cho phiên bản giao thức/protection profile được công nhận. Thay
đổi luật nền cần thiết kế, phiên bản và migration riêng; không giấu trong policy
hay một cuộc bỏ phiếu thông thường. Không tuyên bố user-space chống được mọi OS/
kernel/host compromise.

| Mã | Invariant cứng được đề xuất |
| --- | --- |
| H01 | Quyền phải có nguồn cấp hợp lệ; role, reputation, service và khai báo không tạo quyền |
| H02 | Giữ ràng buộc chủ thể, mesh, thao tác, đối tượng, phạm vi và điều kiện |
| H03 | Authority cấp/thu hồi trong thẩm quyền hiện hành; chữ ký không hợp thức hóa cấp vượt quyền |
| H04 | Không có đường thực thi miễn kiểm tra cho adapter, plugin, retry hoặc công việc con |
| H05 | Governance không ép node thực thi một thao tác bị từ chối |
| H06 | Không phục hồi trust instance đã bị AFM vô hiệu hóa; re-entry là quy trình độc lập |
| H07 | Không tháo enforcement bắt buộc rồi tiếp tục quảng bá cùng protection profile |
| H08 | Thay đổi phải hợp lệ theo thẩm quyền/quy tắc hiện hành, không tự tạo quorum/quyền để phê duyệt chính nó |
| H09 | Phân biệt lỗi thường, nghi ngờ và vi phạm đã xác minh; không bỏ kiểm chứng bằng một lệnh governance |

Governance có thể thay đổi thành viên/Authority, grant, phạm vi và thời hạn nghiệp
vụ, chính sách vận hành, quorum trong giới hạn profile, yêu cầu phiên bản và quyết
định re-entry. Các thay đổi vẫn phải giữ luật nền và dùng quy trình hiện hành.
Chưa chốt số quorum hay floor cụ thể. Đủ chữ ký không làm một hành động phá H01–H09
thành hợp lệ. Đề xuất trái luật bị từ chối chưa phải AFM của node nhận; việc engine
chấp nhận chuyển đổi trái luật cần bằng chứng riêng.

## 5. Khung ủy nhiệm cấp quyền — đề xuất

Authority chỉ cấp đơn phương trong một ủy nhiệm hữu hạn đã được governance phê
duyệt. Ủy nhiệm cần nêu issuer/key/mesh, tập người nhận, loại quyền được cấp, đối
tượng/phạm vi, thời hạn, ngân sách tổng nếu có, quyền cấp tiếp và điều kiện phê
duyệt. Mặc định không có quyền cấp tiếp. Không chia nhỏ grant để vượt hạn mức tổng.

| Hành động | Cách phê duyệt đề xuất |
| --- | --- |
| Cấp/gia hạn quyền nghiệp vụ trong ủy nhiệm cho chủ thể đủ điều kiện | Một Authority; không mở rộng ngoài ủy nhiệm và không vượt thời hạn của nó |
| Enrollment thành viên thông thường | Một Authority chỉ khi được giao và đáp ứng quy trình xác minh |
| Thu hẹp/thu hồi grant thuộc phạm vi quản lý | Một Authority trong ủy nhiệm; không đồng nghĩa quyền thu hồi Authority/tư cách cả mesh |
| Grant ngoài ủy nhiệm; cấp tiếp quyền quản trị/cấp quyền; thay ủy nhiệm | Nhiều bên theo quy trình hiện hành |
| Bổ nhiệm/thu hồi/thay thế Authority; quản trị policy/quorum/epoch/thu hồi diện rộng | Nhiều bên; đúng loại quyết định và profile |
| Tăng quyền cho chính issuer hoặc chủ thể do nó kiểm soát | Không tự phê duyệt; cần phê duyệt độc lập theo chính sách xung đột lợi ích |
| Re-entry sau AFM | Quy trình độc lập; không khôi phục trust cũ |
| Xóa AFM cũ, tháo bảo vệ bắt buộc hoặc tạo đường bỏ kiểm tra | Không hợp lệ kể cả đủ quorum |

Các bên phải ký cùng nội dung đề xuất đầy đủ, bao gồm người nhận, quyền, đối
tượng, phạm vi, điều kiện, thời hạn và governance base liên quan. Nhiều key không
tự chứng minh nhiều bên kiểm soát độc lập. Phê duyệt có thể tự động theo quy tắc,
không nhất thiết là người bấm nút cho từng thao tác. Khi thiếu bên, không tự giảm
quorum. Cách chứng minh độc lập/xung đột lợi ích vẫn cần thiết kế.

## 6. Quyền nghiệp vụ thông thường — phân loại mới để thảo luận

**Đề xuất trước đợt làm rõ; chưa đủ căn cứ để đặc tả SMO.** Cần đối chiếu cơ chế
capability/certificate và nghiệp vụ thực thi gốc trước khi duyệt bất kỳ nhóm nào.

Phân loại theo **khả năng tác động thực tế**, không chỉ tên opcode, role hay vị
trí thư mục. "Thông thường" chỉ phù hợp khi giữ được mọi điều kiện: đã có nghiệp
vụ được phê chuẩn; đối tượng/phạm vi hữu hạn; không sửa ranh giới bảo vệ; không
tiếp cận quyền/secret của host theo đường ngầm; kiểm soát được tác động chuyển
tiếp và tổ hợp với quyền khác. Chưa phân loại được thì không cấp theo ủy nhiệm
thông thường; sự thiếu thông tin đó không tự kích hoạt AFM.

| Nhóm ứng viên | Ví dụ được phép trong khung hẹp | Điều kiện loại khỏi nhóm thông thường |
| --- | --- | --- |
| Quan sát vận hành | Health/metrics tổng hợp đã lọc; trạng thái công việc thuộc phạm vi được cấp | Raw log, secret, payload/output tùy ý, dump bộ nhớ hoặc query tùy ý |
| Đọc dữ liệu nghiệp vụ | Đọc tài nguyên được chủ sở hữu/phê duyệt chính sách đưa vào tập cho phép | Đọc ngoài tập, dữ liệu nhạy cảm chưa được cấp rõ, đường dẫn/alias mở rộng ngầm |
| Ghi dữ liệu nghiệp vụ | Lệnh ứng dụng đã biết, sửa đúng đối tượng/dữ liệu được cho phép | Ghi code, trust/config bảo vệ, namespace hay thứ sẽ được engine nạp làm quyền/code |
| Chạy tác vụ nghiệp vụ đã phê chuẩn | Tác vụ có phiên bản/đầu vào/tác động/phạm vi xác định và kiểm soát được | Shell/code/plugin tùy ý hoặc khả năng tác động host không được giới hạn |
| Quản lý công việc của mình | Xem/hủy công việc đã được ràng buộc với chính chủ thể và scope hợp lệ | Điều khiển job người khác, kill process/service tùy ý, đổi target khi retry |

Đây không phải danh sách capability đã triển khai. Quyền đọc dữ liệu, ghi dữ liệu
và chạy tác vụ chưa tự đủ điều kiện cho ủy nhiệm đầu tiên. Việc bổ sung từng nhóm
cần chứng minh effect boundary, dữ liệu nhạy cảm và tổ hợp quyền tương ứng.

## 7. Đối tượng luôn cần bảo vệ đặc biệt — đề xuất

Nhạy cảm về **tính bí mật** và nhạy cảm về **tính toàn vẹn** khác nhau. Public key
có thể công khai; quyền thay public key đang được tin là vấn đề bảo vệ khác. Việc
đọc một projection đã lọc không cấp quyền sửa đối tượng nguồn.

| Đối tượng | Ranh giới bảo vệ đề xuất |
| --- | --- |
| Private key, credential secret, vật liệu ký/giải mã và recovery | Không có quyền đọc/xuất raw secret trong nghiệp vụ thông thường. Signing/recovery/backup chuyên biệt phải theo protocol riêng, kể cả trường hợp xuất gói recovery mã hóa được thiết kế trước |
| Trust anchor được chọn, Authority set, grant/ủy nhiệm, governance/policy/profile | Không ghi trực tiếp như dữ liệu nghiệp vụ; thay đổi chỉ qua quyết định quản trị hợp lệ. Public/redacted view có thể được cấp riêng |
| AFM decision, invalidation/re-entry evidence, rule/enforcement config | Không xóa/reset bằng nghiệp vụ; chẩn đoán có phân quyền không đồng nghĩa quyền sửa |
| Engine binary, dependency/plugin được nạp, script khởi động, service config và đường dẫn nạp code | Không ghi/thay thế qua quyền dữ liệu thông thường; xét theo tác động lên engine, không theo tên file |
| Ngữ cảnh quyền/phiên, cache quyết định quyền, ánh xạ subject/object/scope | Không cho caller/plugin sửa trực tiếp; view đã lọc không làm nó thành nguồn cấp quyền |
| Audit/evidence chuẩn, trạng thái epoch/revocation/replay/khôi phục | Không edit/restore/truncate như file thông thường; append/retention/migration hợp lệ cần owner/protocol rõ |
| Nhãn phân loại, thành viên nhóm và namespace/alias quyết định scope | Không tự đổi nhãn/nhóm/đích để biến quyền hẹp thành rộng; thay đổi phải giữ hard bounds của grant/ủy nhiệm |

Dữ liệu ứng dụng vẫn có thể nhạy cảm dù không thuộc bảng trên. Không mặc định
mọi thứ trong một thư mục dự án là dữ liệu thông thường. Hai chức năng chung host
cũng không tự tạo isolation; nếu không giới hạn được tác động thì chưa đủ điều
kiện xếp nghiệp vụ thông thường.

## 8. Tổ hợp quyền có thể vượt cấp — các trường hợp phải xét

| Tổ hợp | Khả năng vượt ranh giới cần ngăn |
| --- | --- |
| Ghi artifact/plugin/dependency + reload/nạp/chạy | Từ sửa dữ liệu thành chạy code trong engine/host |
| Ghi cấu hình cấp quyền + yêu cầu refresh/khởi động lại | Từ quyền ghi file thành thay quyền đang có hiệu lực |
| Đổi group/label/alias/đích phân giải + quyền đọc/ghi | Giữ tên quyền nhưng mở rộng chủ thể hoặc tráo đối tượng |
| Tạo retry/job con/chuyển tiếp + mượn credential/service của host | Tác vụ con chạy với quyền rộng hơn yêu cầu ban đầu |
| Backup/restore/snapshot + khởi động/admission | Đưa về trạng thái trust/epoch/AFM cũ và làm nó được chấp nhận lại |
| Đọc vật liệu bí mật + truy cập chức năng cấp/ký | Giả mạo nguồn quyền; secret read không được hợp thức hóa bằng cách chia grant |
| Nhiều grant nhỏ/nhiều lần gia hạn + hạn mức theo từng grant | Vượt ngân sách tổng hoặc kéo quyền quá thời hạn ủy nhiệm |
| Sửa đồng hồ/trạng thái hiệu lực + dùng grant cũ | Biến grant không còn hiệu lực thành được chấp nhận |
| Sửa/xóa bằng chứng + sửa trạng thái quyền | Làm thành phần thay quyền đồng thời kiểm soát căn cứ kiểm chứng nó |

Các ví dụ là phân tích thiết kế, không phải báo cáo đã tái hiện lỗ hổng. Cần xét
tổng quyền hiệu lực, dữ liệu và đường tác động thực tế; không thể chỉ cấm từng
cặp tên capability. Nhiều chữ ký cũng không cho phép phá invariant cứng.

## 9. R0 — đề xuất trước đây đang chờ truy nguyên lại

**Không phải đặc tả đã duyệt.** Cách tiếp cận đã đi quá sớm từ ownership/read
projection sang tự đặt field, bỏ qua đối tượng thực thi và ngữ cảnh Mesh
Certificate. Không dùng các bảng dưới đây để quyết định mô hình Job của SMO.
Mốc 15 phút, ba view, envelope, phase/outcome và admission record đều chưa có
quyết định thiết kế hoặc implementation evidence; chưa được đưa vào RFC.

**Đề xuất để duyệt: cấp quyền đọc các projection quan sát đã lọc, trong một mesh
và trên một tập worker node hữu hạn.** Chưa đưa đọc/ghi file, arbitrary exec hay
quản trị job vào R0. Tên R0 chỉ là nhãn thảo luận, không phải role/capability ID.

| Thành phần | Giới hạn ứng viên |
| --- | --- |
| Issuer | Authority/key cụ thể được ủy nhiệm bởi quyết định governance hợp lệ |
| Người nhận | Danh sách chủ thể đã xác minh và được phê duyệt; không tự thêm người nhận, không tự tăng quyền cho issuer/chủ thể do issuer kiểm soát |
| Target | Danh sách worker NodeID cụ thể trong đúng MeshID; không wildcard hoặc nhóm có thể mở rộng không kiểm soát; Authority/mixed-control node cần quyết định riêng |
| Thao tác | Đọc health summary, metrics summary theo allowlist; đọc metadata trạng thái job gắn với chính người nhận và scope được phê duyệt |
| Đối tượng dữ liệu | Projection có schema/field allowlist; không truy cập trực tiếp store, raw event/log, stdout/payload, secret, memory, query tùy ý hoặc file tùy ý |
| Hiệu lực | Đề xuất ban đầu: grant tối đa **15 phút**, không vượt thời hạn còn lại của ủy nhiệm; con số này **chưa được duyệt**, không phải bảo đảm an toàn |
| Cấp tiếp | Không được; không tạo credential có thẩm quyền cấp quyền |
| Thay đổi trạng thái | Không có lệnh điều khiển/ghi dữ liệu/retry/cancel/restore/reload; việc cấp/thu hồi grant vẫn do owner cấp quyền chuyên biệt xử lý |
| Thu hồi | Authority có thể thu hẹp/thu hồi grant R0 thuộc ủy nhiệm; không được thu hồi Authority hay tư cách mesh bằng quyền này |
| Phê duyệt | Governance phê duyệt ủy nhiệm và hard bounds trước; sau đó issuer cấp grant bên trong khung mà không xin lại quorum từng lần |

R0 không chứng minh quyền đọc luôn ít rủi ro: telemetry có thể lộ topology, dữ
liệu tenant hoặc secret qua labels. Cần duyệt field allowlist, giới hạn truy vấn/
tài nguyên, caller-to-job binding và freshness trước khi triển khai. Không được
lấy request_id/owner do caller tự khai làm căn cứ duy nhất cho "job của mình".

Các health/metrics hiện tại còn gap OBS-01; R0 không quảng bá chúng là trạng thái
thật đã được kiểm chứng. Có schema và permission cũng chưa chứng minh read model
đúng với domain state.

### 9.1. Ba view độc lập và envelope đóng — đề xuất ngày 2026-12-04

Maintainer yêu cầu làm rõ field và cách xác minh "job của mình", tiếp tục ghi
docs và chưa code. Các tên field dưới đây là nhãn thiết kế để duyệt, **không phải
API/ABI đã có**. Chưa coi allowlist này đã được maintainer chấp thuận từng field.

Tách `node_health_summary`, `owned_job_metrics`, `owned_job_status`. Grant phải
nêu view nào được đọc và trên node/scope nào; biết job ID không cấp quyền đọc
node, quyền đọc health không cấp quyền đọc job, quyền xem một job không mặc nhiên
cho phép đếm/tìm toàn bộ job của chủ thể. Có thể cấp từng view riêng, không bắt
buộc đóng gói cả ba thành một quyền.

Envelope dùng đúng allowlist sau, không có map/extension field tự do:

| Field đề xuất | Ý nghĩa và giới hạn |
| --- | --- |
| `view_version`, `view` | Phiên bản schema và một trong ba view đã duyệt; không phải phiên bản binary/build |
| `mesh_id`, `node_id` | Đúng mesh và node nguồn của projection được xác minh; phải nằm trong target grant, không chỉ echo tham số caller |
| `snapshot_id` | Nhận diện snapshot để đối chiếu; không phải token cấp quyền hoặc session ID |
| `observed_at` | Thời điểm nguồn thực sự quan sát dữ liệu, UTC độ phân giải giây hoặc null nếu không xác định; không thay bằng thời điểm gửi response để làm dữ liệu có vẻ mới |
| `freshness` | `fresh`, `stale`, `unavailable`, theo điều kiện freshness được profile định nghĩa |
| `coverage` | `complete`, `partial`, `unavailable`; không diễn giải nguồn thiếu thành trạng thái tốt hoặc số 0 |

`node_id` phải gắn với node nguồn của dữ liệu, danh tính endpoint được xác minh
và scope được cấp. R0 chưa có quyền truy vấn collector tùy ý hay tự đổi route tới
node ngoài target. Binding của gateway/forwarder cần thiết kế riêng trước khi hỗ
trợ; header/URL tự khai không chứng minh node nguồn.

### 9.2. Allowlist dữ liệu của từng view

Ngoài envelope chỉ cho phép các field trong bảng tương ứng. Field mới cần thay
schema/profile có review; serialize toàn bộ object nội bộ rồi cố xóa field nhạy
cảm không phải hợp đồng thiết kế. Không có wildcard, raw JSON hoặc query tùy ý.

| View | Field dữ liệu đề xuất | Quy tắc |
| --- | --- | --- |
| `node_health_summary` | `availability` | `available`, `degraded`, `unavailable`, `unknown`; trạng thái vận hành tổng hợp có nguồn thật, không phải kết luận trusted/AFM |
| `owned_job_metrics` | `window_start`, `window_end` | Cửa sổ UTC do profile cố định; không cho caller tự chọn khoảng thời gian/nhóm/filter tùy ý. Độ dài cửa sổ còn cần chốt |
| `owned_job_metrics` | `accepted_count`, `terminal_count`, `succeeded_count`, `failed_count`, `cancelled_count` | Đếm job gốc thuộc tập được đọc; accepted theo thời điểm nhận, terminal/outcome theo thời điểm kết thúc trong cửa sổ. Không đếm lại event/retry attempt; thiếu dữ liệu đủ phạm vi thì field liên quan null |
| `owned_job_metrics` | `running_count` | Số job gốc đang chạy tại snapshot, chỉ trong tập được đọc; không phải tổng worker load |
| `owned_job_status` | `job_id`, `record_version` | ID logic do admission owner tạo, không tái sử dụng cho job khác; version để nhận diện bản ghi, không có quyền sửa owner/scope |
| `owned_job_status` | `phase` | Projection `accepted`, `running`, `terminal`, `unknown`; cần mapping kiểm chứng từ trạng thái thật, không tạo FSM mới |
| `owned_job_status` | `outcome` | Null khi chưa terminal; khi có kết quả thật: `succeeded`, `failed`, `cancelled`, hoặc `unknown` nếu chưa map đủ. Không suy success từ việc không thấy lỗi |
| `owned_job_status` | `accepted_at`, `started_at`, `finished_at` | Timestamp từ nguồn engine, UTC độ phân giải giây; giá trị chưa có/không xác minh được là null |

Metrics được tính trên tập job qua **toàn bộ phép kiểm tra quyền đọc hiện hành**
trong 9.4, không chỉ lọc bằng subject. Counts có thể giảm khi scope bị thu hẹp hoặc
thu hồi; đây là thống kê của tập hiện được đọc, không phải counter lifetime toàn
node. Các count dùng snapshot/cửa sổ nhất quán và nói rõ phạm vi; không giả rằng
accepted trong cửa sổ phải bằng terminal trong cửa sổ. R0 ban đầu chưa cộng job con
hoặc mở API traversal cây job; mapping retry/job con còn phải đặc tả ở nguồn.

Các field/tập dữ liệu **không thuộc R0 ban đầu**:

- Params, input, stdout/stderr, output/result payload, exception/error message,
  stack trace, đường dẫn, tên file, command, tên contract do người dùng đặt.
- Owner khác, danh sách người dùng/peer, topology, IP/MAC/hostname, PID, key/cert,
  grant/session/credential ID, ngữ cảnh quyền, rule và bằng chứng/reason AFM.
- Raw log/event/span/trace, trace ID, metric name/label tự do, endpoint Prometheus
  toàn node, CPU/RAM/uptime/queue toàn node và số lượng job của người khác.
- Parent/child job IDs, vị trí queue, tiến độ/duration suy đoán, build/OS/runtime
  version hoặc chi tiết check/component tùy ý.

Owner nội bộ và scope vẫn cần để kiểm tra quyền, nhưng không vì vậy tự xuất chúng
trong response. Health tổng hợp vẫn có thể lộ thông tin vận hành gián tiếp: phải
cấp rõ view này, không tuyên bố zero information leakage. AFM và dữ liệu chẩn đoán
chi tiết cần quyền/profile riêng.

### 9.3. Admission record làm căn cứ ownership — đề xuất

"Job của mình" nghĩa là job được admission owner liên kết với **effective
initiator đã xác minh**, không phải máy đang thực thi hoặc service giữ bản ghi.
Client-supplied job/request ID là correlation input, không phải bằng chứng sở hữu.

Admission record cần giữ binding có owner/lifetime/integrity rõ, tối thiểu về mặt
ngữ nghĩa: mesh; principal của initiator đã xác minh; ngữ cảnh admission/trust;
job ID do engine tạo; target node(s); đối tượng/phạm vi thao tác được chấp thuận;
căn cứ quyết định admission/grant; lineage nếu có. Phần owner/nguồn admission
không được đổi bởi status update, plugin, retry hay dữ liệu caller. Những thay
đổi vận hành hợp lệ dùng bản ghi/version có kiểm soát, không đổi âm thầm scope
ban đầu. Chưa chọn storage format, chữ ký, hash, khóa hoặc isolation bảo vệ record.

**Đính chính:** không mở quyết định Node-vs-user/app IAM nữa. Maintainer xác nhận
Node/máy và ngữ cảnh mesh/certificate là mô hình cần theo. App/source metadata
không thành owner account. Binding vừa nêu chỉ là đề xuất trước đây; cần trace
ngữ nghĩa đầy đủ của đối tượng thực thi và bằng chứng ngữ cảnh certificate,
không mặc định chỉ ghép NodeID với Job.id là đủ.

R0 đầu tiên đề xuất chỉ hỗ trợ job gốc có initiator trực tiếp đã xác minh. Không
hỗ trợ impersonation, tự đổi owner hay proxy khai hộ bằng header. Một future
gateway cần bằng chứng on-behalf được xác minh riêng; không tự coi nó là owner
hay tin chủ thể nó tự ghi. Job nội bộ/system hoặc legacy thiếu binding không
mặc nhiên thuộc người đang đọc; chưa có bằng chứng thì không phục vụ qua R0.

### 9.4. Điều kiện trả một job — tất cả phải cùng đúng

1. Phiên/người gọi và grant R0 được xác minh, còn hiệu lực theo trạng thái
   governance/revocation/freshness được profile chấp nhận tại điểm quyết định đọc.
2. Grant ràng buộc đúng caller principal, mesh, loại view và node nguồn thực tế;
   possession của một chuỗi job ID không thay thế bước này.
3. Admission record có provenance/integrity kiểm chứng được; mesh và effective
   initiator khớp caller. Không lấy owner do caller đưa vào hoặc role `admin`
   làm điều kiện thay thế.
4. Job thuộc admission/trust context được phép truy cập. Session mới không tự
   đổi owner: reconnect thông thường có thể đọc lịch sử nếu grant hiện tại và
   context cho phép; re-entry sau AFM không tự thừa hưởng lịch sử context cũ.
   Quy tắc continuity/key rotation/re-entry cụ thể còn phải chốt.
5. Node nguồn/target và scope gốc được ghi nhận của job nằm trong phạm vi đọc
   metadata R0 hiện hành. Cùng owner nhưng khác mesh, node hoặc resource scope
   vẫn không được trả. Grant đọc metadata là quyết định riêng; không tự dùng
   lại quyền thực thi cũ và không cấp lại quyền thực thi qua việc đọc lịch sử.
6. Tạo projection allowlist từ snapshot phù hợp với quyết định đọc, không ghép
   record của job khác hoặc thêm field từ request. Phải chốt điểm kiểm tra và
   xử lý thay đổi quyền/record trong lúc đọc; không hứa thu hồi tức thì toàn mesh
   khi partition hoặc phiên bản governance chưa được xác minh đủ.

`owned_job_metrics` áp dụng cùng phép kiểm tra **trước** khi đếm. Nếu sau này có
list/pagination, phải lọc trước count/page/cursor; cursor cần binding với caller,
mesh, scope, view và snapshot cùng điều kiện hiệu lực. R0 ban đầu chỉ đề xuất
lookup một job đã biết và summary cố định, chưa có list/search/cursor API.

Không phân biệt công khai "job của người khác tồn tại" với "không có job đó";
đề xuất một kết quả object-level `not_available` cùng cấu trúc response. Lỗi
xác thực phiên vẫn theo protocol riêng. Không trả owner, topology, lý do từ chối
chi tiết hoặc row count không được phép. Đây không phải lời hứa timing bằng nhau
hay đã chống được mọi kênh suy đoán; resource limits và lookup behavior cần test.

Thiếu hoặc không khớp binding thì không trả dữ liệu. Một lookup bị từ chối là
enforcement bình thường, không tự kích hoạt AFM. Chỉ chuyển sang kết luận AFM khi
có đủ bằng chứng cho invariant bị engine vi phạm theo hợp đồng đã duyệt.

### 9.5. Kiểm tra hành vi cần thiết — chưa thực thi

| Trường hợp thiết kế | Kết quả yêu cầu |
| --- | --- |
| Owner đúng, mesh/node/view/scope/context/grant hợp lệ | Chỉ trả field allowlist, nguồn trạng thái thật |
| Cùng NodeID nhưng mesh khác | Không trả dữ liệu |
| Cùng owner nhưng R0 không bao phủ node hoặc scope gốc của job | Không trả dữ liệu; metrics cũng không đếm |
| Tráo job ID/owner header hoặc endpoint/node nguồn | Không mở rộng quyền; không xác nhận tồn tại job của người khác |
| Caller là worker/service thực thi nhưng không phải initiator được phép | Không suy thành chủ sở hữu |
| Hai app trên cùng node | Không tạo ownership IAM mới; kiểm soát nguồn hoạt động theo thiết kế gốc cần trace, không hứa cách ly account |
| Grant execution cũ hết hạn, grant metadata hiện tại hợp lệ và đủ binding | Có thể đọc metadata được cấp; không được thực thi lại |
| Re-entry/rotate identity hoặc record legacy thiếu bằng chứng continuity | Không tự chuyển ownership; chờ hợp đồng continuity/migration được duyệt |
| Nguồn mất dữ liệu hoặc trạng thái chưa map | Unknown/null/unavailable phù hợp; không fake success/healthy/zero |
| Cố yêu cầu raw log, label, payload hoặc field ngoài schema | Không xuất field đó, không fallback sang object nội bộ |

Đối chiếu nguồn hiện tại: `OutputManager::StoredResult` mới có node/contract/
execution/status/error/timestamp, chưa tự cung cấp admission ownership nêu trên;
API Telemetry tổng quát nhận metric/label tự do và xuất snapshot, không tự thành
R0 projection. Đây là giới hạn của các surface đã đọc, không phải audit toàn bộ
admission hay một kết luận đã có/đã vá lỗi phân quyền. Không expose trực tiếp các
surface đó thành R0 chỉ vì chúng compile được.

## 10. Những điểm cần chốt tiếp trước khi đưa vào RFC

**Ưu tiên mới:** hoàn tất đối chiếu discussion/RFC/SPEC/code cho mô hình
Node/mesh/certificate, đối tượng và ID thực thi, quyền/điểm/đồng thuận, cùng
local record vs state commit trước. Danh sách R0 cũ dưới đây chưa phải thứ tự
triển khai; không tiếp tục mở schema từ các giả định chưa được trace.

1. Duyệt hoặc điều chỉnh phân loại nghiệp vụ, đối tượng bảo vệ và phạm vi R0.
2. Chỉ xét lại view/field sau khi trace được mô hình thực thi; không yêu cầu
   user/app ownership. Làm rõ certificate/session/context continuity và quyền
   đọc/trạng thái theo nguồn cũ; chưa chốt window/freshness hay binding tự đặt.
3. Chốt thời hạn, freshness, clock assumptions, hạn mức tổng và điều kiện gia hạn;
   15 phút hiện chỉ là một đề xuất cụ thể để thảo luận.
4. Chốt xung đột lợi ích/độc lập của approver và quorum floor theo profile; không
   tự chọn số chữ ký hoặc coi nhiều key là nhiều bên độc lập.
5. Chọn nguồn bằng chứng/TCB và quyết định nào được bảo vệ độc lập; phân biệt
   attempt bị chặn, thiếu bằng chứng và chuyển đổi vi phạm đã xác minh.
6. Đối chiếu RFC 0002/0006/0016/0029/0046: phần nào là làm rõ, phần nào cần
   amendment/migration. Không biến ý tưởng mới thành lời khẳng định code đã có.

Khi một nhóm đã được duyệt: ghi maintainer decision và lý do, cập nhật đúng phần
RFC kèm compatibility/acceptance criteria, rồi mới giao việc triển khai hữu hạn.
Không dùng việc build docs thành công làm bằng chứng AFM hoặc R0 hoạt động.
