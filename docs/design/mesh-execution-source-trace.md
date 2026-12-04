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

### Nguồn gốc đã phục dựng

Nguồn dưới đây được đọc tại baseline nêu trên. Nhãn Accepted/Draft/Frozen là
nhãn tài liệu báo cáo, **không phải chứng nhận code thực hiện đúng**. Các nguồn
archive có tên thuật toán cũ; không dùng chúng ghi đè amendment crypto hiện hành.

| Kết luận có nguồn | Nguồn gốc/section | Giới hạn |
| --- | --- | --- |
| Identity của node khác membership theo mesh; capability bắt nguồn membership; session gắn tập quyền với lần thực thi/kết nối | [Discussion gốc §7.1, dòng 610–644](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/docs/archive/planning/DISCUSSION_Protocol_Auth_Transport_NET.md#L610-L644) | Đây là nghĩa được ghi nhận, không tự chứng minh đầy đủ binding trong code |
| Một node có nhiều membership; mỗi mesh có policy, capability, trust, Authority, epoch, route và history riêng | [Discussion §7.9](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/docs/archive/planning/DISCUSSION_Protocol_Auth_Transport_NET.md#L990-L1018), [§15.11](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/docs/archive/planning/DISCUSSION_Protocol_Auth_Transport_NET.md#L2181-L2204) | Multi-mesh là ràng buộc gốc; cùng máy không có nghĩa cùng quyền/lịch sử giữa các mesh |
| Máy tham gia tự sinh key/CSR, được ký public key để nhận certificate | [Discussion 0035, dòng 96–105 và 134–142](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/docs/archive/discussions/DISCUSSION_0035_PKI_GOVERNANCE.md#L96-L142) | Discussion tự ghi Draft/NOT for implementation; tên "chốt" hay chữ User trong diagram không tạo account principal |
| Contract ban đầu là đề xuất thực thi có Requester/Responder/Witness và metadata/record | [RFC 0001](../../RFC/0001-contract.md), [SPEC ban đầu §7.2–7.5](https://github.com/diofteso/smoframework/blob/84188b0/SPEC.md#L296-L370) | Body Accepted nhưng index báo superseded; không lấy nó làm reusable Contract definition hiện hành |
| Intent tách khỏi Contract definition; definition được compiler biến thành DAG theo môi trường node | [RFC 0023 §1/§3](../../RFC/0023-contract-architecture.md), [§local-first/no DAG sync](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0023-contract-architecture.md#L183-L251) | Body Draft/index Accepted; RFC 0025 còn ghi supersedes 0023. Cần quyết định rõ hiệu lực từng phần |
| Membership Certificate mang MeshID/capability/epoch; quyền hiệu lực có ngữ cảnh session | [RFC 0006](../../RFC/0006-mesh-identity-certificate.md), [RFC 0002](../../RFC/0002-capability.md), [RFC 0014](../../RFC/0014-session-lifecycle.md) | Discussion gốc giải thích quan hệ; còn phải trace từng ingress/runtime/effect, không xem certificate hay session number là đủ tự thân |

Chuỗi **ý định thiết kế** có thể đọc từ các nguồn: node trong ngữ cảnh membership
phát sinh intent/yêu cầu → chọn node/capability/policy và bằng chứng liên quan →
Contract/plan/DAG/runtime → kết quả/record. Đây chưa là đặc tả một object Job duy
nhất hay bằng chứng toàn bộ chuỗi đã được nối trong sản phẩm.

### Không hợp nhất các ID theo tên

| Đối tượng/ID | Nguồn quy định | Điều chưa được phép suy ra |
| --- | --- | --- |
| ContractID | [RFC 0023:137–144](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0023-contract-architecture.md#L137-L144) hash canonical definition; [RFC 0028:28–36](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0028-contract-runtime.md#L28-L36) hash publisher/name/version/ABI/semantic hash | Hai preimage khác nhau; chưa có equivalence/migration được chứng minh |
| ExecutionID phân tán và TraceID | [RFC 0028:38–56](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0028-contract-runtime.md#L38-L56) | Công thức ExecutionID chưa nêu MeshID/epoch/canonical selected-node encoding; không tự thêm vào hoặc khẳng định cross-mesh uniqueness |
| request_id và runtime result execution_id | [RFC 0035:185–215](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0035-runtime-architecture.md#L185-L215) | UUID request khác execution; comment contract_id "or plan_id" chưa đủ để đồng nhất definition với plan |
| ExecutionInfo.execution_id | [RFC 0037:64–78](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0037-runtime-service-injection.md#L64-L78) là uint64 kèm parent/requester/node/mesh/epoch | Chưa có mapping chuẩn tới ExecutionID hash 32 byte của 0028 |
| PlanID/StepID | [RFC 0035 §ExecutionPlan](../../RFC/0035-runtime-architecture.md), [RFC 0038](../../RFC/0038-execution-state-machine.md) | Plan, step và một lần thực thi không phải cùng đối tượng; không gọi mọi step là job |
| Job.id | [RFC 0044 §3.2:123–146](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0044-runtime-scheduler.md#L123-L146) bao một task opaque, có priority/retry/cron | RFC Draft, không định nghĩa distributed Job xuyên mesh hay ownership envelope |
| intent_id/session_id packet | [RFC 0041 §2.6–2.7](../../RFC/0041-runtime-bridge.md) | Correlation transport không tự là Node identity/certificate hoặc Job ID; Draft có requester=session_id cần hòa giải |

Không chọn một ID bất kỳ làm "JobID thật" trước khi xác định producer, namespace,
consumer và quan hệ qua từng ranh giới. R0 cần theo mô hình đó, không quyết định
mô hình bằng một projection trả về.

### Nội dung thực thi, kết quả và điểm

Intent chứa mục tiêu/opcode/parameters; Contract definition mô tả cách làm và
ABI; runtime invocation nhận method/typed arguments. [RFC 0026](../../RFC/0026-contract-abi.md)
và [RFC 0036](../../RFC/0036-contract-abi-freeze.md) tách input/output schema và
ContractResult (status, data/binary, actions, metrics). [RFC 0043](../../RFC/0043-serialization-layer.md)
là Draft cho serialization/schema; không gọi bản đề xuất đó đã hoạt động.

[RFC 0038](../../RFC/0038-execution-state-machine.md) quy định state ở cấp
Plan/Step; [RFC 0039](../../RFC/0039-nextaction-model.md) mô tả NextAction. Trạng
thái scheduler, RuntimeResult và kết quả từng node phải có mapping rõ; không tự
thay chúng bằng phase/outcome giản lược của R0 cũ. Design về tổng hợp kết quả từng
node còn có trong [Discussion 0033 §OutputManager](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/docs/archive/discussions/DISCUSSION_0033_CLI_THREE_MODE_ARCHITECTURE.md#L386-L420),
nhưng discussion tự ghi Draft và không chứng minh fan-out đã hoàn chỉnh.

Điểm tin cậy là Citizen/Execution/Witness/Consistency, được đánh giá cục bộ theo
[RFC 0004](../../RFC/0004-trust.md)/[0017](../../RFC/0017-trust-engine.md).
Routing cost kiểu RTT và resource/time budget là trục khác. Gas metering được
nhắc trong kế hoạch WASM ([RFC 0035:500](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0035-runtime-architecture.md#L500),
archive PLAN Sprint 36H), không phải chứng cứ đã có execution-credit, giá, thanh
toán hay settlement chung cho Job. Chưa tìm thấy schema thống nhất cho các phần
này trong corpus đã rà; không kết luận về conversation/tài liệu chưa được cung cấp.

### Đường chạy product và các carrier hiện tại

Nhánh source đọc product path đồng bộ, các type/producer/consumer và CMake tại
baseline. Không chạy request, không đánh giá policy/auth behavior hay private
security findings. Những liên kết chưa chứng minh không được viết thành một
reproduction bypass.

```text
CLI network_execute
  -> PacketDispatcher / registered opcode handler
  -> ContractRegistryService -> RuntimeBridge
  -> RuntimeKernel -> runtime ExecutionPlan -> inline PlanExecutor
  -> contract execution -> RuntimeResult
  -> response adapter / ActionExecutor
```

Nguồn: [CLI context:766–864](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/cmd/smo-cli/cli_context.cpp#L766-L864),
[node dispatch:1562](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/node_runtime.cpp#L1562),
[registry adapter:280–315](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/contract_registry_service.cpp#L280-L315),
[kernel:349–410](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/runtime_kernel.cpp#L349-L410).
Đây là source path đã đọc, không phải chứng nhận demo native hai máy.

| Carrier / ranh giới | Producer/consumer được thấy | Điều không đồng nhất |
| --- | --- | --- |
| CLI Intent và core Intent | [CLI Intent](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/cmd/smo-cli/intent_parser.hpp#L48) chứa command/selector/options; [core Intent](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/intent/intent.h#L12-L34) có ID/requester/targets/parameters | Không có adapter/caller compiler được chứng minh trên đường network_execute; không suy cùng tên là cùng model |
| Packet metadata | [Packet:31–65](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/protocol/packet/packet.h#L31-L65) tách route/message kind, session ID và intent_id legacy in-memory không serialize | Không dùng route/message ID hoặc legacy intent_id làm JobID xuyên mạng |
| Runtime request/result | [runtime_types:665–706](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/runtime_types.hpp#L665-L706); [kernel:66–84,451–454](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/runtime_kernel.cpp#L66-L84): execution ID tạo từ counter cục bộ rồi chuyển string | Không có bằng chứng tương đương distributed ExecutionID hash của RFC 0028 hay uniqueness qua process/mesh |
| Runtime plan/step | [Default resolver:755–774](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/runtime_types.hpp#L755-L774) đặt plan_id từ contract string và một step mặc định | Plan name, immutable definition và execution attempt vẫn là các nghĩa khác nhau |
| Compiler plan/graph/task | [GraphBuilder:8–29](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/compiler/graph/builder.cpp#L8-L29) đặt graph.intent_id từ plan.contract_id; graph_id từ contract+time; task tN | Không bảo toàn core Intent.id theo tên trường; chưa có adapter graph → runtime plan/caller compiler trong dirs đã rà |
| Scheduling | [Scheduler.Task/ScheduledTask](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/scheduler.hpp#L30-L49) có task_id/target_nodes/assigned_node | Không có bằng chứng là Job opaque của RFC 0044 hoặc đối tượng distributed execution thống nhất |
| Metadata action/event | [ActionExecutor:117–120](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/action_executor.cpp#L117-L120) dùng legacy packet intent/session cho metadata retry; kernel có execution ID riêng | Trace/correlation cần mapping rõ; không gọi các string/counter đó một JobID duy nhất |
| Kết quả | [kernel:75–80](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/runtime_kernel.cpp#L75-L80) lấy output/actions/metrics từ output bước cuối; [response:305–315](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/contract_registry_service.cpp#L305-L315) gửi raw contract output ở nhánh thông thường | Chưa là envelope chứa toàn bộ ID/status/metrics và per-node/per-step outcomes của một Job phân tán |
| Persisted ExecutionRecord | [EventStore record](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/event_store.hpp#L55-L78) có participant/hash/status; writer upsert tồn tại | Search chưa thấy product writer gọi upsert_execution trong phạm vi; type/query tồn tại không chứng minh record được ghi end-to-end |

Node identity, Certificate và domain Session có source association: Certificate
có mesh/capability/epoch, Session lưu peer NodeID+certificate
([certificate.hpp:73–85](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/certificate/certificate.hpp#L73-L85),
[session.hpp:87–93](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/session/session.hpp#L87-L93)).
Nhưng source linkage từ mesh-qualified initiating Node/certificate/session tới
toàn bộ execution metadata/result chưa được chứng minh trên bridge path đã rà.
Không suy chỉ từ các field mesh_id/requester đã khai báo là chuỗi đã được nối.
Không suy ngược điều đó thành một kết luận đã kiểm thử về bảo mật.

CMake còn phân biệt compiled với reachable: `smo_runtime_engine` và `smo_runtime`
có các owner riêng; `ExecutionEngine` được build nhưng chưa tìm product submit
caller trong phần rà. [compiler/CMakeLists](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/compiler/CMakeLists.txt)
chưa đưa facade compiler.cpp vào target. SDK Client là declaration/INTERFACE,
không đồng nhất với package embedding hiện đã có consumer. Không sửa các gap
này bằng việc đổi tên type cho giống nhau trong tài liệu.

### Ma trận record, đồng thuận, đồng bộ và commit

| Miền | Thiết kế/đích tác động | Source hiện có và giới hạn |
| --- | --- | --- |
| Quyết định thực thi | [RFC 0003:11–23](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/RFC/0003-witness.md#L11-L23): Responder quyết định; Witness attests, không vote/execute; có local fallback | [WitnessSelector](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/trust/witness.cpp#L7-L38) có lựa chọn/fallback; chưa kiểm chứng toàn bộ protocol thực thi/witness |
| Record của bên tham gia | RFC 0001 ghi ba bên lưu record | Mô hình cũ đã báo superseded; record của các bên không tự là ledger toàn mesh, và trường hợp không có Witness chưa được mô tả đủ |
| EventBus/audit/history/AfterCommit | Quan sát và lưu bằng chứng thực thi | [middleware:102–116](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/middleware.cpp#L102-L116), [EventBus](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/event_bus.cpp#L5-L28), [History](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/history.cpp#L73-L130): callback/store cục bộ; tên AfterCommit không chứng minh network consensus |
| Membership/address mapping/liveness | [RFC 0027](../../RFC/0027-network-layer.md): bootstrap/gossip/event sync và PeerStore | [Gossip](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/discovery/gossip.cpp#L158-L195) → [MembershipSync](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/network/sync/membership_sync.cpp#L265) → local table/PeerStore. Chưa có nguồn xác lập quorum-commit cho mọi mapping |
| SQLite transaction | Durability/atomicity tại store trên một node | [PeerStore:189–202](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/discovery/peer_store.cpp#L189-L202): BEGIN/COMMIT local, không là sự đồng ý của mesh |
| Governance | [RFC 0016](../../RFC/0016-governance-protocol.md): proposal/vote/threshold/commit cho state quản trị | [GovernanceEngine:410–435](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/governance/governance.cpp#L410-L435) đổi trạng thái proposal sau checks cục bộ. Method commit không tự chứng minh mọi effect/replication/durability toàn mạng |
| Authority HA/Raft | Kế hoạch log replication/HA được ghi riêng; archive Discussion 0041 gọi log là stub | [RaftEngine abstract](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/consensus/raft_log.hpp#L63-L76), [InMemoryRaftLog](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/consensus/raft_log.cpp#L7-L58) được build; chưa tìm concrete production engine/caller trong phạm vi tìm kiếm |
| Contract registry/DAG | RFC 0023 local-first/pull definitions, no global registry và no DAG sync | Contracts có trong sync interface; [SyncDeltaService:134–150](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/sync_delta_service.cpp#L134-L150) vẫn có routing/contracts stub và manifest logging |
| Anti-entropy | Đồng bộ/repair các domain state có kiểu riêng, không phải job ledger | [DaemonSyncBackend:255–294](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/runtime/node_runtime.cpp#L255-L294) trả delta/snapshot rỗng; [AntiEntropy:43–120](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/network/sync/anti_entropy.cpp#L43-L120) còn mô tả exchange/repair đầy đủ là tương lai. Counter repair không chứng minh repair thật |

Vì vậy, thông tin mạng thiết yếu có producer/consumer/sync/persistence riêng,
không mặc định phải vote toàn mesh mỗi lần đổi địa chỉ. Ngược lại cũng không nói
"không có consensus ở đâu cả": governance và kế hoạch HA là miền khác. Yêu cầu
nhất quán chính xác của từng loại state vẫn phải chốt từ nguồn và mục tiêu.

### "Ông Kẹ" đã có tên và vai trò trong lịch sử

[Discussion 0040 §11:1067–1091](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/docs/archive/discussions/DISCUSSION_0040_Release_0.0.1_Plan.md#L1067-L1091)
nêu rõ cơ chế: trust scoring bốn thành phần, decay/penalty, dưới threshold thì
SUSPECT, loại khỏi Selector (trừ explicit target), có thể quarantine qua quyền
governance. Score là cục bộ; digest là hint, không tự thành quyền thực thi.

Tuyên bố archive "already defined" chưa chứng minh dây nối tự động đầy đủ:
[Selector:521–535](https://github.com/diofteso/smoframework/blob/ef678bb31bfb00e031b0d675ff1acb5f7c9e2380/core/select/selector.cpp#L521-L535)
vẫn dùng trust_score mặc định 0.5/TODO; phần Suspect được đọc trong Discovery
đến từ heartbeat misses. WitnessSelector đọc TrustManager thực, nhưng đó không
tự chứng minh vòng execution outcome → trust → selection → quarantine đã hoạt
động xuyên suốt. Không đổi tên cơ chế cũ thành AFM vô hiệu hóa trust vĩnh viễn;
quan hệ với RFC 0046 là quyết định phải làm rõ, không phải lý do xây thêm manager.

### Các mâu thuẫn cần giữ nguyên cho lần quyết định tiếp theo

1. **Shared plan hay node-local DAG:** RFC 0005 yêu cầu immutable plan chung;
   RFC 0023 yêu cầu DAG theo môi trường từng node và không sync DAG, nhưng vẫn
   nói giữ 0005. Logical plan chung + local executable graph là một khả năng để
   thảo luận, **chưa phải quyết định đã có**.
2. **Danh tính definition/run/plan/task:** các ID ở bảng trên khác preimage,
   kiểu và namespace. Chưa có mapping chuẩn xuyên mesh/certificate/transport/
   runtime. Không tự alias để làm R0 dễ hơn.
3. **Hiệu lực tài liệu:** RFC 0023 body Draft/index Accepted; RFC 0001 body
   Accepted/index superseded. Ưu tiên phải dựa quyết định/amendment và ý định gốc,
   không dựa số RFC hay một nhãn đơn lẻ.
4. **Có lịch sử consensus:** [SPEC `84188b0`:955–958](https://github.com/diofteso/smoframework/blob/84188b0/SPEC.md#L955-L958)
   có Stage 6 Full Consensus/multi-witness trust-weighted; commit `2818ae0` đổi
   thành Full Networking. Không xóa ý tưởng cũ bằng một câu "SMO chưa từng có
   consensus", cũng không suy rằng mọi execution cần quorum.
5. **Governance conflict/partition:** RFC 0016 vừa có mô tả fail-closed conflict,
   vừa cho partition-local histories và manual fork resolution. Base hash check
   tự nó chưa chứng minh distributed uniqueness; không quảng bá guarantee từ tên
   commit hay ví dụ prose.
6. **Compile/cache identity:** RFC 0023 có input parameters/environment nhưng
   cache key mô tả ContractID+environment; chưa rõ graph có độc lập tham số không.
7. **Evidence khi không có Witness:** nguồn cũ yêu cầu ba bên lưu record nhưng
   cho local fallback. Không bịa chữ ký/người tham gia thứ ba khi không có Witness.

### Lịch sử thiết kế đã đối chiếu

| Commit | Dấu mốc | Không suy thành |
| --- | --- | --- |
| `84188b0` | SPEC ban đầu, contract invocation ba bên, ý tưởng future Full Consensus | Schema Job hiện hành đã hoàn chỉnh |
| `2818ae0` / `6b38732` | Mesh identity/membership/capability/session; networking rewrite và multi-mesh gap analysis | Tự động chứng minh implementation hiện tại tuân thủ |
| `535e5c0` | RFC 0023 tách Intent/definition/compiler/DAG | Mọi mâu thuẫn với 0005 đã được giải quyết |
| `afda82d` | RFC 0028 ID và Contract Runtime | ExecutionID local hiện nay đã tương đương distributed hash |
| `984a5be` / `719ba37` | Runtime/ABI/service injection; bridge/serialization/scheduler proposals | Draft trở thành implementation chỉ nhờ commit có tên refactor |
| `028393e` / `377c93a` | Di chuyển và tổ chức lại docs archive | Ngày chấp nhận mới cho các ý tưởng lịch sử |

### Phạm vi và bằng chứng của đợt truy nguyên

- Baseline có **970 tracked paths**. Số đếm là phạm vi inventory, không là tỉ lệ
  đã audit. Mọi tìm kiếm chỉ trong public tracked source; không quét private,
  untracked hoặc build tree.
- Nhánh lịch sử inventory **109** Markdown/text trong RFC/archive, term-scan
  toàn file **85**, **24** inventory-only (legacy reference và các báo cáo
  triage/debug không dùng để suy schema). Đọc sâu các mục liên quan của RFC
  0001–0006/0014/0016/0017/0023/0025/0026/0028/0035–0045, discussion gốc §7/§15,
  discussion 0033–0035/0037, SPEC và ARCHITECTURE; phần còn lại chỉ search/đọc đoạn.
- Nhánh commit/sync search các tracked Markdown/C++/header/CMake: **1.605** dòng
  match trong **244** file, trong tổng **150** Markdown của baseline. Đọc đầy đủ
  các file bounded của RaftLog, sync backend/service/anti-entropy, EventBus,
  WitnessSelector và service liên quan; các domain khác đọc đoạn/call-site.
- Nhánh implementation ghi **52** file với blob IDs tại baseline trong
  [coverage manifest](./mesh-execution-code-coverage.json). Manifest được điều
  phối đối chiếu lại bằng Git tree: 52/52 blob IDs khớp; đó là kiểm tra provenance
  nguồn, không phải 52 file đã pass behavior. Phạm vi gồm CLI/node path, carrier
  ID, compiler/runtime/scheduler types, certificate/session metadata và CMake.
  Không review policy/auth enforcement, async/concurrency, mọi CLI fan-out, WASM,
  toàn bộ recovery/persistence hay mọi function của 52 file.
- Metadata GitHub Discussions của public repo `diofteso/smoframework` được kiểm
  tra ngày 2026-12-04: API trả **0 discussion**. Archive trong Git và lịch sử
  commit vẫn là nguồn đã rà; không tuyên bố đã đọc các chat/external discussion
  không được cung cấp.
- Có source-history bằng `git log --follow`, `git log -S` và selected diff/
  snapshots. Không đọc mọi commit/snapshot từng dòng. Điều phối đã kiểm tra chéo
  discussion §7.1/§7.9/§15.11, RFC 0001/0003/0005/0017/0023/0028/0037/0041/0044,
  lịch sử Stage 6 và các source commit/sync/selector đại diện.
- Không chạy build/test runtime, SSH/Linux, probe bảo mật hay sửa production
  code. Docs validation không chứng minh các behavior ở đây đã hoạt động.

### Những quyết định tiếp theo phải có nguồn

1. Định nghĩa đối tượng thực thi phân tán theo ý định maintainer, sau đó chỉ rõ
   definition, intent/invocation, logical plan, local graph, execution attempt và
   queue task khác nhau thế nào. Chốt mapping ID trước schema R0.
2. Chốt ngữ cảnh Node/membership certificate/capability/session xuyên request,
   target, effect và result; không thêm account ownership để vá thiếu binding.
3. Hòa giải cùng logical plan với DAG theo môi trường node; xác định hash/param/
   cache identity và thay đổi nào tạo attempt/replan mới.
4. Xác định từng loại agreement: Responder decision, Witness attestation, result
   comparison, governance quorum, HA replication hay cơ chế dự định khác. Không
   tự chọn số bên đồng thuận và không ép mọi log vào commit.
5. Khôi phục scoreboard/selection/resource budget đúng vai trò; chỉ thêm cơ chế
   cost/accounting nếu có yêu cầu và quyết định riêng.
6. Chốt quan hệ cơ chế trust/"ông kẹ" hiện có với AFM đề xuất, rồi mới xét API/
   observation view từ model đã làm rõ. Không viết lại RFC hay code theo schema
   R0 trước đây chỉ vì schema đã được ghi docs.

Đợt này hoàn tất **ba nhánh truy nguyên có giới hạn**, không gọi term scan hoặc
archive ghi "COMPLETE" là semantic review toàn codebase. Source và design vẫn
có khoảng trống/mâu thuẫn; phần chưa rà phải tiếp tục theo scope mới.
[Gap register](../project/quality-audit.md) tiếp tục quản lý discrepancy; RFC
0046 vẫn Review, không có AFM/R0 implementation mới.
