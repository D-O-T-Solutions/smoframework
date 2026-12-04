# Node, Mesh Certificate và thực thi phân tán — truy nguyên nguồn

- Ngày bắt đầu: **2026-12-04**.
- Trạng thái: **Đang điều tra tài liệu và source; chưa phải đặc tả mới**.
- Baseline truy nguyên: `ef678bb31bfb00e031b0d675ff1acb5f7c9e2380`.
- Yêu cầu maintainer: đọc discussion/RFC/SPEC và code bằng subagents; ghi docs
  ngay; chưa code, chưa chạy thử nghiệm runtime hay kết nối máy Linux.

## Làm rõ mô hình từ maintainer

1. Node đại diện một máy. Mesh là phạm vi mạng mà các node thỏa thuận hợp tác,
   có định danh/ngữ cảnh riêng. Một máy có thể tham gia nhiều mesh.
2. Trong từng mesh, node có Mesh Certificate mang năng lực tương ứng. Việc máy
   có thể thực thi không đồng nghĩa được phép thực thi ngoài năng lực được cấp.
3. SMO không cần account-centric IAM hoặc user/app ownership cho R0. Nhận biết
   app đang chạy phục vụ kiểm soát nguồn hoạt động, không tự thành tầng owner.
4. Máy khởi tạo và máy thực thi có thể khác nhau. Tuy nhiên, ownership chỉ là một
   phần của mô hình: phải xác định yêu cầu phát sinh dưới ngữ cảnh mesh/certificate
   nào và các đối tượng thực thi phối hợp ra sao.
5. Log/audit/history, xác nhận kết quả, witness/đồng thuận thực thi, đồng bộ state
   và governance/network commit không được đồng nhất thành một ledger toàn mạng.
6. Mapping địa chỉ/thông tin mạng là ví dụ maintainer yêu cầu truy nguyên phần
   state thiết yếu; **chưa xác nhận rằng mọi mapping đều dùng một kiểu commit**.
7. Cơ chế xử lý an toàn/"ông kẹ" phải được tra lại giải pháp đã có; không tự thêm
   một manager, protocol hay cơ chế bất biến mới để thay cho việc hiểu nguồn.
8. Giá trị cốt lõi là phân chia năng lực thực thi giữa các máy: yêu cầu trong mesh
   đi đến node có năng lực phù hợp, qua Contract/Runtime và trả kết quả. Cách định
   danh/liên kết từng đối tượng trong chuỗi này vẫn phải có nguồn, chưa đóng thành
   một schema ownership đơn giản.

Các trao đổi đính kèm là đầu vào giải thích ý định, không tự chứng minh nội dung
hay mức triển khai của repository. Mọi claim từ đó vẫn cần đối chiếu nguồn.

## Sửa hướng thảo luận R0

[Ghi chú AFM](./afm-design-notes.md) giữ các đề xuất cũ để truy vết nhưng đánh dấu
chưa đủ căn cứ. Không lấy `owned_job_status`, `phase`, `outcome`, mốc TTL, generic
principal hay Job.id từ Scheduler làm mô hình Job xuyên mesh. Không cấp ID/schema
hoặc sửa RFC chỉ để khớp với những field đã tự đề xuất.

Các định danh request/execution/intent/contract/plan/DAG/step/task/job có thể thuộc
những lớp khác nhau. Chỉ hợp nhất hay xác lập quan hệ khi có nguồn và call path.
Không tự diễn giải "điểm" thành gas/execution-credit hoặc tự chọn ngưỡng đồng
thuận; cần phân biệt điểm tin cậy, chi phí, tài nguyên và quyết định witness.

## Câu hỏi phải truy nguyên

| Chủ đề | Điều phải xác lập từ nguồn |
| --- | --- |
| Đối tượng và ID | Job dùng theo nghĩa nào; ai tạo ID; quan hệ với intent/request/invocation/plan/DAG/step/task; namespace theo mesh/certificate ra sao |
| Certificate/quyền | MeshID và certificate/key/session nào làm căn cứ; năng lực yêu cầu/cấp/hiệu lực; target và phạm vi đối tượng; kiểm soát nguồn app nếu có |
| Nội dung thực thi | Opcode, contract/version/method, arguments/parameters, dữ liệu đầu vào và DAG khác nhau ở đâu |
| Kết quả và trạng thái | Input/output/result/error/NextAction; state của đối tượng nào, ai ghi/đọc; timeout/retry/cancel/compensate |
| Điểm, tài nguyên, đồng thuận | Trust/witness/consistency scores, policy/quorum/ack nếu có, thời gian/resource limits; cơ chế credit/gas có nguồn hay không |
| Record cục bộ | Log, audit, history, telemetry, persisted event/result; producer/consumer/retention và phạm vi local/remote |
| State thiết yếu | Membership, authority/epoch/revocation, mapping/address/network/sync; cơ chế proposal/commit/quorum/version/merge thực sự được thiết kế và được code hỗ trợ |
| Lịch sử và mức thực hiện | Discussion là ý tưởng hay quyết định; RFC có amendment/supersession gì; source được build/có consumer hay chỉ declaration/orphan |

## Phân công truy nguyên

| Luồng | Phạm vi | Kết quả bắt buộc |
| --- | --- | --- |
| Lịch sử và specification | Public archived discussions/SPEC, RFC và lịch sử Git liên quan | Claim → file/section/line → trạng thái thiết kế/lịch sử → mâu thuẫn/chưa rõ |
| Implementation | Product entry points, build targets, types/ID, producer/consumer đến kết quả | Call path có nguồn; phân biệt source active, unbuilt, stub và surface chưa đủ bằng chứng |
| Commit/consensus/persistence | Tài liệu và code cho mapping/network state, governance/sync, witness và logs | Ma trận state → owner → scope → ai đồng ý/commit → persist/replicate; không phỏng đoán |
| Điều phối | Đọc đối chiếu kết quả, inventory coverage và cập nhật ghi chú | Tách maintainer intent, documented design, implementation, conflict và unreviewed |

Đọc/sàng lọc toàn corpus không đồng nghĩa đã hiểu/kiểm chứng toàn codebase. Báo
cáo phải liệt kê tập đã tìm kiếm, phần đọc kỹ, phần chỉ tìm kiếm và phần chưa rà.
Không gọi thiếu kết quả tìm kiếm là bằng chứng không tồn tại. Các sửa chữa test
đang dở được giữ riêng, không gộp vào baseline/code của lần truy nguyên này.

## Kết quả đã đối chiếu

Đang thu thập. Chưa chốt mô hình Job, schema R0, ngưỡng đồng thuận hoặc danh sách
state cần commit. Các kết quả tiếp theo phải có nguồn và giới hạn cụ thể trước
khi trở thành kết luận. [Gap register](../project/quality-audit.md) tiếp tục quản
lý các discrepancy; RFC 0046 vẫn Review, không có AFM/R0 implementation mới.
