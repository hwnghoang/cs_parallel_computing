# Concurrent Set - Hướng dẫn chạy

Bài thực nghiệm so sánh hai cách đồng bộ danh sách liên kết có thứ tự:

- **Coarse-Grained Locking**: dùng một `std::mutex` cho toàn bộ danh sách.
- **Optimistic Synchronization**: duyệt danh sách không khóa, khóa hai nút liền kề, rồi kiểm tra trạng thái bằng `validate()`.

## Các file

| File | Vai trò |
|---|---|
| `concurrent_set.hpp` | Khai báo interface `ConcurrentSet`, hai lớp triển khai và các nút dữ liệu. |
| `concurrent_set-v2.cpp` | Triển khai các thao tác `add`, `remove`, `contains`, các test CLI và benchmark. |
| `test_correctness-v2.py` | Biên dịch C++, chạy test chính xác, benchmark hiệu năng và vẽ biểu đồ. |

## Thư viện và công cụ cần cài

### C++ trên Windows

- Trình biên dịch GCC hỗ trợ C++17, ví dụ MSYS2/UCRT64 g++.
- Standard Library và `pthread` của hệ thống/compiler.

Kiểm tra:

```powershell
g++ --version
```

Không cần cài thư viện C++ bên thứ ba.

### Python

Cần Python 3 và hai thư viện:

- `matplotlib`
- `numpy`

Cài bằng:

```powershell
python -m pip install matplotlib numpy
```

Kiểm tra:

```powershell
python -c "import matplotlib, numpy; print(matplotlib.__version__, numpy.__version__)"
```

## Chạy nhanh toàn bộ test

Mở PowerShell tại thư mục chứa ba file:

```powershell
cd C:\01_Kai\Hoc_ki_1_2026\TTSS\Assignment2
python test_correctness-v2.py
```

Script sẽ:

1. Hỏi tên máy (ví dụ `Lenovo-PC`), tạo thư mục `output_Lenovo-PC\` nếu chưa có, rồi biên dịch `concurrent_set-v2.cpp` vào đó.
2. Chạy năm tiêu chí đúng đắn trên cả hai biến thể.
3. Chạy test hiệu năng với 1, 2, 4, 8, 12 luồng, key range mặc định `100000` và ba tỷ lệ đọc/ghi.
4. Chỉ chạy benchmark khi toàn bộ test đúng đắn đều pass.
5. Benchmark hai priority-list dưới nhiều luồng bằng workload push/pop.
6. Tạo:
   - `output_<tên-máy>\benchmark_results.csv`
   - `output_<tên-máy>\benchmark_comparison.png`
   - `output_<tên-máy>\priority_benchmark_results.csv`
   - `output_<tên-máy>\priority_benchmark_comparison.png`

Chỉ chạy benchmark priority-list (bỏ qua test và benchmark set thông thường):

```powershell
python test_correctness-v2.py --priority-only
```

Có thể truyền tên máy trực tiếp để không cần nhập prompt:

```powershell
python test_correctness-v2.py --machine-name Lenovo-PC --priority-only
```

Tên máy được làm sạch các ký tự không hợp lệ trong tên thư mục; chạy lại cùng tên sẽ ghi đè các file kết quả cùng tên trong thư mục đó.

## Biên dịch thủ công

```powershell
New-Item -ItemType Directory -Force output_Lenovo-PC
g++ -std=c++17 -O2 -Wall -Wextra -pthread concurrent_set-v2.cpp -o output_Lenovo-PC\concurrent_set_test.exe
```

Sau đó có thể gọi từng test CLI.

## Chạy từng test CLI

Cú pháp chung:

```text
output_<tên-máy>\concurrent_set_test.exe <coarse|optimistic> <unit|priority|priority-bench|disjoint|stress|bench> [tham số]
```

### Test API priority open-list

```powershell
.\output_Lenovo-PC\concurrent_set_test.exe coarse priority
.\output_Lenovo-PC\concurrent_set_test.exe optimistic priority
```

Hai lệnh kiểm tra thứ tự ưu tiên theo `f`, tie-break theo `h`/`g`/`node_id` và khả năng chèn bản ghi decrease-key mới bằng `generation`.

### Benchmark priority-list nhiều luồng

```powershell
.\output_Lenovo-PC\concurrent_set_test.exe coarse priority-bench 8 1000 1000
.\output_Lenovo-PC\concurrent_set_test.exe optimistic priority-bench 8 1000 1000
```

Tham số: `<số luồng> <thời gian ms> <số phần tử ban đầu>`. Mỗi luồng thực hiện push hoặc pop với xác suất 50/50. Báo cáo gồm tổng throughput, số push/pop thành công, pop khi queue rỗng và kích thước queue cuối.

### Test tuần tự

```powershell
.\output_Lenovo-PC\concurrent_set_test.exe coarse unit
.\output_Lenovo-PC\concurrent_set_test.exe optimistic unit
```

### Test hai luồng không gian khóa riêng

```powershell
.\output_Lenovo-PC\concurrent_set_test.exe coarse disjoint 8 5000 200
.\output_Lenovo-PC\concurrent_set_test.exe optimistic disjoint 8 5000 200
```

Tham số: `<số luồng> <số thao tác mỗi luồng> <số khóa mỗi luồng>`.

### Test stress với không gian khóa dùng chung

```powershell
.\output_Lenovo-PC\concurrent_set_test.exe coarse stress 16 5000 10
.\output_Lenovo-PC\concurrent_set_test.exe optimistic stress 16 5000 10
```

Tham số: `<số luồng> <số thao tác mỗi luồng> <phạm vi khóa>`.

### Benchmark cố định thời gian

```powershell
.\output_Lenovo-PC\concurrent_set_test.exe coarse bench 8 350 100000 80
.\output_Lenovo-PC\concurrent_set_test.exe optimistic bench 8 350 100000 80
```

Tham số: `<số luồng> <thời gian ms> <phạm vi khóa> <phần trăm read>`.

Ví dụ `80` nghĩa là workload 80% contains, 10% add và 10% remove.

## Kết quả

- Kết quả test CLI được in dưới dạng JSON trên stdout.
- `test_correctness-v2.py` in bảng PASS/FAIL, throughput theo từng workload và tỷ lệ optimistic/coarse.
- `output_<tên-máy>\benchmark_results.csv` lưu dữ liệu trung bình và độ lệch chuẩn qua ba lần thử.
- `output_<tên-máy>\benchmark_comparison.png` lưu biểu đồ throughput và tốc độ mở rộng theo luồng.
- `output_<tên-máy>\priority_benchmark_results.csv` và `output_<tên-máy>\priority_benchmark_comparison.png` lưu kết quả benchmark priority-list. Mặc định benchmark này chạy 3 lần cho mỗi implementation và thread count.
- Với key range lớn, benchmark cho mỗi trial có thể mất lâu hơn vì script pre-populate khoảng một nửa key range trước khi đo; timeout mặc định của benchmark đã đặt 120 giây.

## Lưu ý

- Chạy PowerShell hoặc terminal tại thư mục dự án vì script tìm `concurrent_set-v2.cpp` và `concurrent_set.hpp` theo working directory.
- Trên Windows, ThreadSanitizer không được kích hoạt tự động. Cách này yêu cầu chạy trên Linux/macOS với GCC/Clang hỗ trợ `-fsanitize=thread`.
