# BÁO CÁO BÀI 1 - THUẬT TOÁN A* TUẦN TỰ

## 1. Tóm tắt

Báo cáo trình bày chương trình A* tuần tự trên mạng đường OpenStreetMap (OSM)
ở khu vực trung tâm Quận 1, Thành phố Hồ Chí Minh. Chương trình có hai chế
độ:

1. A* vô hướng tối ưu tổng chiều dài tuyến đường.
2. A* vector trả về các tuyến Pareto theo hai tiêu chí: chiều dài và thời gian
   di chuyển ước lượng.

Chương trình hỗ trợ heuristic thay đổi theo quá trình tìm kiếm và heuristic
có nhiễu. Tính đúng đắn được kiểm tra bằng cách so sánh với Dijkstra, vét cạn
các đường đơn trên đồ thị nhỏ, kiểm tra lại từng cạnh của tuyến, thử các trường
hợp biên và chạy trên các cặp nút của mạng OSM.

Kết quả kiểm thử mới nhất: **PASS**, gồm 214 kiểm tra thuật toán và 20 kiểm tra
trên mạng đường thực. Bộ dữ liệu hiện tại là một snapshot khu vực nhỏ, không
phải mạng đường toàn Thành phố Hồ Chí Minh.

## 2. Yêu cầu và phạm vi thực hiện

Đề bài yêu cầu:

| Yêu cầu | Cách thực hiện |
|---|---|
| Cài đặt A* tuần tự trên mạng đường thực | `scalar_astar` tìm tuyến theo chiều dài trên đồ thị OSM có hướng |
| Tìm tuyến giữa hai vị trí | CLI nhận hai cặp latitude/longitude rồi gắn mỗi vị trí vào nút đường gần nhất |
| Xử lý heuristic động | Thuật toán có chế độ tính lại độ ưu tiên các phần tử đang chờ mở rộng |
| Xử lý heuristic không chắc chắn | CLI tạo heuristic có nhiễu bị chặn; chế độ an toàn không dừng sớm |
| Hàm đánh giá dạng vector | `pareto_astar` giữ nhiều nhãn và trả về các chi phí không bị trội theo (mét, giây) |
| Kiểm tra tính đúng | So sánh với Dijkstra và vét cạn, kiểm tra tuyến, đồ thị ngẫu nhiên và dữ liệu OSM |

Phạm vi báo cáo là bài A* được mô tả trong đề người dùng cung cấp. Nếu Assignment
2 còn các bài hoặc yêu cầu khác, báo cáo này không thay thế các phần đó.

## 3. Mô hình hóa mạng đường

### 3.1. Đỉnh và cạnh

Mạng đường được biểu diễn bằng `networkx.MultiDiGraph`:

- Mỗi nút OSM là một đỉnh, lưu tọa độ `(latitude, longitude)`.
- Mỗi đoạn giữa hai nút liên tiếp của một way là một cạnh.
- Đồ thị có hướng để thể hiện đường một chiều.
- Đồ thị đa cạnh giữ được nhiều đoạn đường khác nhau nối cùng một cặp nút.
- Khóa cạnh lưu ID way và thứ tự đoạn để có thể xác minh đúng cạnh của tuyến.

Đường hai chiều được thêm theo cả hai hướng. Với các giá trị `oneway` được hỗ
trợ, chương trình chỉ thêm chiều hợp lệ; trường hợp `oneway=-1` được đảo hướng.
Các way không được phép truy cập theo một số tag truy cập xe cơ giới như `no`
hoặc `private` sẽ bị bỏ qua.

### 3.2. Chi phí cạnh

Chiều dài của cạnh được tính bằng công thức Haversine trên mặt cầu:

```text
length(e) = khoảng cách cung lớn giữa hai tọa độ đầu mút, đơn vị mét
```

Chương trình sử dụng bán kính Trái Đất `6,371,009 m`. Đây là khoảng cách địa lý
giữa các nút OSM, không phải số đo khảo sát thực địa.

Thời gian của cạnh được ước lượng từ chiều dài và tốc độ:

```text
time(e) = length(e) / speed(e), đơn vị giây
```

Tốc độ mặc định được chọn theo loại đường; nếu tag `maxspeed` là một số dương
hợp lệ thì số đó được dùng thay cho mặc định. Tốc độ được đổi từ km/h sang m/s
khi tính thời gian.

### 3.3. Dữ liệu và phạm vi địa lý

Nguồn dữ liệu là OpenStreetMap. Yêu cầu tải dùng hộp tọa độ:

```text
106.690 <= longitude <= 106.708
10.770 <= latitude <= 10.783
```

OSM có thể trả về các nút được tham chiếu bởi way nằm ngoài hộp yêu cầu. Vì vậy
phạm vi tọa độ thực tế của các nút được giữ trong đồ thị rộng hơn hộp yêu cầu:

```text
Latitude:  10.7676105 đến 10.7846634
Longitude: 106.6838744 đến 106.7125456
```

Đồ thị được nạp trong lần kiểm tra có:

| Thông tin | Giá trị |
|---|---:|
| Nút | 3,069 |
| Cạnh có hướng | 5,000 |
| ID way khác nhau trong cạnh | 761 |

Đây là snapshot một vùng nhỏ quanh Quận 1, không phải toàn bộ Quận 1 hoặc toàn
bộ TP.HCM. Tọa độ đầu vào được gắn vào nút gần nhất trong đồ thị. Chương trình
không nội suy vị trí trên cạnh và không cộng khoảng cách từ tọa độ ban đầu đến
nút được gắn vào chi phí tuyến. Vì thế, kết quả chỉ nên diễn giải cho các vị
trí thuộc vùng mạng đã tải.

## 4. A* vô hướng

### 4.1. Hàm đánh giá

Với một đường đi hiện tại đến nút `n`:

```text
g(n) = chi phí thực đã đi từ nguồn đến n
h(n) = ước lượng chi phí còn lại từ n đến đích
f(n) = g(n) + h(n)
```

`g(n)` được tính bằng cách cộng trọng số các cạnh thực. `h(n)` chỉ dùng để xếp
thứ tự ưu tiên mở rộng trong hàng đợi; chương trình trả chi phí thực từ `g`,
không trả `f` làm chi phí tuyến.

Mã nguồn dùng heap để lấy phần tử có `f` nhỏ nhất. Khi tìm được đường tốt hơn
đến một nút, chương trình cập nhật chi phí tốt nhất và cạnh cha. Các bản ghi cũ
không bị xóa khỏi heap; chúng bị bỏ qua khi lấy ra nếu chi phí của chúng không
còn bằng giá trị tốt nhất hiện tại. Cách làm này cho phép cập nhật và mở rộng
lại nút mà không cần khóa `CLOSED` vĩnh viễn.

### 4.2. Heuristic chiều dài

Heuristic mặc định trong CLI là khoảng cách đường chim bay từ nút hiện tại đến
đích. Theo bất đẳng thức tam giác, khoảng cách thẳng không lớn hơn tổng chiều
dài các đoạn đường nối hai điểm. Do đó, với mô hình chiều dài này, nó là cận
dưới hợp lý cho chi phí còn lại.

Khi dùng heuristic tĩnh thỏa điều kiện dừng của A*, thuật toán dừng khi nút
đích được lấy ra khỏi heap. Cài đặt vẫn cho phép cập nhật lại một nút nếu sau
đó tìm thấy đường tốt hơn, thay vì giả định mọi heuristic đều nhất quán.

### 4.3. Chế độ an toàn

`scalar_astar(..., safe=True)` không dừng ngay khi lấy đích ra khỏi heap mà tiếp
tục xử lý các nhãn còn lại. Chế độ này được dùng trong CLI khi bật
`--uncertain`, vì heuristic có thể vượt quá chi phí thật và không còn bảo đảm
điều kiện dừng sớm.

## 5. Heuristic động và không chắc chắn

### 5.1. Heuristic động

Giao diện heuristic nhận:

```text
heuristic(node, target, step)
```

`step` là số lần mở rộng đã thực hiện. Khi bật `dynamic=True`, trước mỗi lần
lấy nút tiếp theo, thuật toán tính lại ưu tiên của các phần tử còn hiệu lực
trong OPEN và tạo lại heap. Điều này hỗ trợ heuristic thay đổi theo bước tìm
kiếm, nhưng tốn `O(|OPEN|)` công việc cho mỗi lần mở rộng.

Trong test, heuristic động được tạo từ ID nút và số bước, để kiểm tra thuật
toán với giá trị thay đổi theo thời gian. Trong CLI, `--dynamic` bật cơ chế
tính lại ưu tiên. Nếu không bật `--uncertain`, giá trị heuristic khoảng cách
vẫn không đổi theo bước; khi bật cả hai tùy chọn, mỗi lần gọi heuristic có thể
nhận một hệ số ngẫu nhiên mới.

### 5.2. Heuristic không chắc chắn

CLI hỗ trợ `--uncertain`. Giá trị heuristic chiều dài được nhân với hệ số ngẫu
nhiên trong khoảng `[0.8, 1.2]`. Seed mặc định là `20261105`, giúp cùng một
lệnh có thể tái lập chuỗi số ngẫu nhiên trong cùng môi trường thực thi.

Đây là mô hình nhiễu minh họa, không phải mô hình xác suất được hiệu chỉnh từ
dữ liệu giao thông. Với A* vô hướng, chế độ uncertain đồng thời bật chế độ an
toàn để tránh phụ thuộc vào heuristic admissible khi dừng sớm.

## 6. A* vector và tập Pareto

### 6.1. Vector chi phí

Mỗi tuyến được đánh giá theo hai thành phần:

```text
C(P) = (length(P), time(P))
```

Trong đó chiều dài tính bằng mét và thời gian ước lượng tính bằng giây. Một
chi phí `a` trội hơn hoặc bằng `b` nếu cả hai thành phần của `a` không lớn hơn
thành phần tương ứng của `b`. Nếu có ít nhất một thành phần nhỏ hơn, `b` không
cần giữ lại tại nút đó.

### 6.2. Quản lý nhãn

`pareto_astar` không chỉ lưu một chi phí tốt nhất cho mỗi nút. Nó lưu nhiều
nhãn không bị trội tại mỗi nút. Mỗi nhãn giữ:

- Nút hiện tại.
- Vector chi phí `(length, time)`.
- Nhãn cha.
- Cạnh dùng để đến nút.

Khi sinh nhãn mới, thuật toán loại nhãn bị một nhãn hiện có trội; đồng thời
loại các nhãn cũ bị nhãn mới trội. Sau khi OPEN được xử lý hết, các nhãn còn
sống tại đích tạo thành Pareto front và được dựng lại thành các tuyến.

Heap sắp xếp vector `f` theo thứ tự từ điển để chọn thứ tự xử lý. Thuật toán
không dừng sớm ở đích mà tiếp tục xử lý hết các nhãn còn hiệu lực, vì vậy kết
quả Pareto không phụ thuộc vào việc heuristic có xếp đúng thứ tự tối ưu hay
không, với điều kiện trọng số hữu hạn, không âm và thuật toán hoàn tất.

Heuristic vector trong CLI là:

```text
h_length = khoảng cách đường chim bay
h_time = h_length / 13.4
h = (h_length, h_time)
```

`13.4 m/s` là tốc độ tham chiếu cố định cho thành phần thời gian, không phải tốc
độ cực đại được suy ra từ toàn bộ cạnh. Vì vậy thành phần này không được khẳng
định là cận dưới thời gian trong mọi trường hợp. Nó chỉ dùng để sắp xếp ưu tiên;
việc vét hết các nhãn OPEN là yếu tố quan trọng để trả Pareto front.

## 7. Giao diện chạy chương trình

Chạy từ thư mục `A2_Ex1_A_Algorithm`:

```powershell
python cli_astar.py 10.7765 106.6925 10.7810 106.7040 --mode scalar
```

Chạy vector Pareto:

```powershell
python cli_astar.py 10.7765 106.6925 10.7810 106.7040 --mode vector
```

Chạy với heuristic động và không chắc chắn:

```powershell
python cli_astar.py 10.7765 106.6925 10.7810 106.7040 --mode scalar --dynamic --uncertain
```

Thứ tự tọa độ là:

```text
source_latitude source_longitude target_latitude target_longitude
```

CLI in kết quả JSON ra terminal và mặc định lưu ảnh cùng JSON dưới
`output/astar_route.png` và `output/astar_result.json`. Có thể đổi tên bằng
`--png` và `--json`.

## 8. Thiết kế kiểm thử tính đúng

Các kiểm tra nằm trong `test_astar.py`, không phụ thuộc framework test bên
ngoài.

### 8.1. Đối chứng Dijkstra

Trên đồ thị kiểm thử, chi phí scalar được so sánh với
`networkx.dijkstra_path_length`. Dijkstra không dùng heuristic nên là đối
chứng độc lập cho chi phí đường ngắn nhất theo chiều dài.

### 8.2. Xác minh cấu trúc tuyến

Với mỗi tuyến trả về, test lần lượt kiểm tra:

1. Cạnh bắt đầu tại nút hiện hành.
2. Cạnh có tồn tại trong `MultiDiGraph` với đúng edge key.
3. Tổng các trọng số của cạnh bằng chi phí được báo cáo.
4. Nút cuối đúng là đích.

### 8.3. Vét cạn Pareto trên đồ thị nhỏ

Trên đồ thị nhỏ, test liệt kê các đường đơn bằng
`networkx.all_simple_edge_paths`, tính vector chi phí độc lập, rồi so sánh tập
không bị trội với kết quả `pareto_astar`.

### 8.4. Ca biên và đồ thị ngẫu nhiên

Test bao gồm:

- Nguồn trùng đích.
- Không có đường đến đích.
- Heuristic không nhất quán khiến một nút cần được mở lại.
- Heuristic overestimate làm dừng sớm sai; chế độ `safe=True` phải tìm được
  chi phí tối ưu.
- Trọng số âm, vô hạn hoặc NaN.
- Nút nguồn không tồn tại.
- 30 đồ thị có hướng ngẫu nhiên với seed cố định.

### 8.5. Mạng đường thực

Test lấy 20 cặp nút ngẫu nhiên từ mạng OSM và so sánh A* với Dijkstra; nếu có
tuyến, nó còn kiểm tra lại các cạnh và tổng chiều dài.

### 8.6. Kiểm tra CLI heuristic động

Test chạy CLI hai lần trên cùng cặp tọa độ, một lần heuristic tĩnh và một lần
với `--dynamic`. Kết quả được ghi vào thư mục tạm, sau đó kiểm tra chi phí tuyến
hai lần chạy bằng nhau và số node mở rộng ở chế độ dynamic không nhỏ hơn static.
Chế độ dynamic dùng `safe=True`, vì heuristic thay đổi theo bước không đảm bảo
điều kiện dừng sớm của A*.

## 9. Kết quả thực nghiệm

Lần chạy được ghi trong `output/astar_scalar.json` và
`output/astar_vector.json` sử dụng:

```text
Nguồn nhập: (10.7765, 106.6925)
Đích nhập:  (10.7810, 106.7040)
Node nguồn gần nhất: 8359904042
Node đích gần nhất: 7529106312
```

Khoảng cách từ tọa độ nhập đến node được gắn lần lượt khoảng `30.78 m` và
`68.87 m`. Những khoảng cách snap này không được cộng vào chi phí tuyến.

### 9.1. Scalar A*

| Chỉ số | Kết quả |
|---|---:|
| Chiều dài tuyến | 2,263.699 m |
| Số lần mở rộng | 1,529 |

Hình minh họa: [astar_scalar.png](./output/astar_scalar.png).

### 9.2. Vector Pareto A*

Ba lựa chọn Pareto được trả về:

| Chiều dài | Thời gian ước lượng |
|---:|---:|
| 2,263.699 m | 249.065 s |
| 2,267.492 m | 231.601 s |
| 2,288.634 m | 226.220 s |

Các tuyến thể hiện sự đánh đổi: tuyến ngắn nhất không phải tuyến có thời gian
ước lượng thấp nhất. Trong lần chạy này thuật toán mở rộng 6,548 nhãn và tạo
6,658 nhãn tổng cộng.

Hình minh họa: [astar_vector.png](./output/astar_vector.png).

### 9.3. Kết quả test

Lệnh:

```powershell
python test_astar.py
```

Kết quả lần kiểm tra gần nhất:

```text
status = PASS
algorithm_checks = 214
real_network_checks = 20
random_graphs = 30
random_seed = 20261105
```

## 10. Đối chiếu với các ghi chú notebook được cung cấp

Phần này đối chiếu mã hiện tại với các vấn đề được nêu trong văn bản đính kèm.
Notebook gốc không nằm trong thư mục làm việc, vì vậy các vấn đề notebook dưới
đây được dẫn theo ghi chú của người dùng, không phải kết quả chạy lại notebook.

| Vấn đề nêu trong ghi chú | Cách mã hiện tại xử lý |
|---|---|
| Tính ưu tiên láng giềng từ chi phí của nút cha thay vì chi phí ứng viên | Tính `candidate = cost + edge_weight`, sau đó đưa `candidate + h(neighbor)` vào heap |
| Dùng trạng thái thời gian thay đổi giữa các cạnh anh em | Heuristic nhận bước tìm kiếm riêng; không thay đổi một biến thời gian dùng chung cho các cạnh trong vòng lặp |
| Khóa `CLOSED` vĩnh viễn, không mở lại nút khi tìm thấy đường tốt hơn | Cập nhật `best`, thêm bản ghi mới vào heap và bỏ bản ghi lỗi thời khi lấy ra |
| Truy cập cạnh không phù hợp với đồ thị đa cạnh | Duyệt `out_edges(..., keys=True, data=True)` và lưu đúng edge key |
| Dùng chênh lệch tọa độ thay cho khoảng cách địa lý | Dùng khoảng cách Haversine theo mét |
| Trả `f` ở đích thay vì chi phí đường đã đi | Trả `best[target]` là tổng trọng số thực |
| Heuristic có giao diện không thống nhất | Hai thuật toán dùng heuristic dạng `(node, target, step)` |
| Tải bản đồ lặp lại và xử lý lỗi tải không rõ ràng | Có snapshot offline đi kèm và hàm nạp kiểm tra dữ liệu |

## 11. Giới hạn và hướng phát triển

1. **Phạm vi bản đồ:** dữ liệu hiện tại chỉ là một vùng nhỏ ở trung tâm TP.HCM.
   Muốn tuyên bố hỗ trợ tuyến giữa các điểm bất kỳ trên toàn thành phố cần thay
   snapshot bằng mạng toàn thành phố và kiểm tra lại hiệu năng.
2. **Gắn tọa độ:** vị trí chỉ được snap vào node gần nhất; chương trình chưa
   kiểm tra tọa độ có nằm trong phạm vi địa lý dữ liệu hay không. Điểm ngoài
   vùng có thể bị gắn vào một node ở rìa.
3. **Mô hình giao thông:** tốc độ là mặc định hoặc `maxspeed` dạng số. Chương
   trình chưa mô hình hóa ùn tắc theo thời gian, đèn giao thông, thời gian rẽ,
   hạn chế rẽ từ relation, các luật truy cập có điều kiện hoặc tốc độ theo
   hướng.
4. **Thời gian là ước lượng:** kết quả giây không phải ETA trực tiếp từ dịch
   vụ giao thông thực.
5. **Heuristic uncertain:** nhiễu `[0.8, 1.2]` chỉ là mô hình minh họa, chưa
   được hiệu chỉnh từ dữ liệu thực.
6. **Hiệu năng dynamic:** làm mới toàn bộ OPEN tốn `O(|OPEN|)` cho mỗi lần mở
   rộng. Cách này phù hợp minh họa và đồ thị hiện tại; mạng lớn có thể cần cập
   nhật ưu tiên theo phiên bản.
7. **Thành phần thời gian của vector heuristic:** hằng số `13.4 m/s` không bảo
   đảm là cận dưới với mọi cạnh. Kết quả Pareto dựa vào việc xử lý hết nhãn,
   còn heuristic chỉ ảnh hưởng thứ tự xử lý.

## 12. Kết luận

Phần triển khai đáp ứng các ý chính của đề bài: A* tuần tự trên đồ thị đường
thực, heuristic có thể thay đổi hoặc không chắc chắn, hàm đánh giá vector và
cách kiểm tra tính đúng bằng các đối chứng độc lập. Kết quả hiện tại được xác
nhận bằng bộ test PASS và có ảnh minh họa scalar/vector.

Kết luận cần giới hạn đúng theo dữ liệu: chương trình đã kiểm tra trên snapshot
OSM của một vùng nhỏ quanh Quận 1, chưa phải trên toàn bộ mạng đường TP.HCM.
Các con số thời gian là kết quả của mô hình tốc độ đơn giản, không đại diện cho
tình hình giao thông thực.

## Tài liệu tham khảo

1. Đề bài “The A* Algorithm in the Sequential World”, do người dùng cung cấp.
2. Ghi chú đối chiếu slide và notebook trong tài liệu đính kèm của người dùng.
   Tài liệu gốc của slide/notebook không có trong thư mục làm việc để kiểm tra
   độc lập.
3. OpenStreetMap contributors, dữ liệu bản đồ khu vực TP.HCM, giấy phép ODbL
   1.0. URL truy vấn và thông tin hash được lưu trong
   `data/provenance.json`; thông tin bản quyền tại
   <https://www.openstreetmap.org/copyright>.
