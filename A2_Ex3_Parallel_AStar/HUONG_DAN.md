# Hướng dẫn chạy Bài 3 (A* song song) trên máy của bạn

Mục tiêu: chạy test và benchmark trên máy của bạn, rồi gửi lại **một file**
`results_<tên>.tar.gz`. Chỉ cần **một lệnh**, mất khoảng 20–40 phút tùy máy.

Đề bài yêu cầu số máy thử nghiệm ít nhất bằng số thành viên, nên kết quả từ máy
của mỗi người đều cần.

## Bước 1: Chuẩn bị máy

- Cắm sạc (với laptop) và chọn chế độ nguồn **Best performance**.
- Tắt các chương trình nặng (game, trình duyệt nhiều tab, ...).
- Không dùng máy trong lúc chạy.

## Bước 2: Chọn một trong ba cách

Đặt tên kết quả theo mẫu `platform<số>_<tên>`, không dấu, không khoảng trắng,
ví dụ `platform2_trang`. Bên dưới, thay `platform2_trang` bằng tên của bạn.

### Cách A: Windows có Docker Desktop (khuyên dùng trên Windows)

Không cần cài trình biên dịch. Mở Docker Desktop, đợi đến khi nó báo *Engine running*.
Mở PowerShell, `cd` vào thư mục `A2_Ex3_Parallel_AStar`, rồi chạy:

```powershell
docker run --rm -v "${PWD}:/work" -w /work gcc:15 bash -c "apt-get update -qq && apt-get install -y -qq python3-matplotlib > /dev/null && bash run_all.sh platform2_trang"
```

Lần đầu Docker tải image `gcc:15` (khoảng 1,5 GB).

Kết quả là số đo trên Linux chạy trong máy ảo của Windows, nên khi báo cáo hãy ghi rõ
"Docker/WSL2 trên Windows".

### Cách B: Windows với MSYS2

1. Cài MSYS2 nếu chưa có: `winget install MSYS2.MSYS2`.
2. Mở Start Menu → **MSYS2 UCRT64** (đúng tên này) và chạy:
   ```bash
   pacman -S mingw-w64-ucrt-x86_64-gcc
   ```
3. Trong cửa sổ đó, chạy:
   ```bash
   cd /d/duong/dan/toi/A2_Ex3_Parallel_AStar
   ./run_all.sh platform2_trang
   ```

Nếu báo `Permission denied` khi chạy `build/test_astar` hoặc `build/bench_astar`, đó là
**Smart App Control** của Windows chặn chương trình vừa biên dịch, không phải lỗi code.
Hãy dùng Cách A.

### Cách C: Linux hoặc macOS

```bash
sudo apt install g++ python3-matplotlib     # Linux (Ubuntu/Debian)
xcode-select --install                      # macOS
cd A2_Ex3_Parallel_AStar
./run_all.sh platform2_trang
```

## Bước 3: Script làm gì

1. Giải nén bản đồ HCMC (`data/hcmc.graph.gz`) nếu chưa giải nén.
2. Biên dịch `test_astar` và `bench_astar`.
3. Ghi cấu hình máy vào `sysinfo.txt`.
4. Chạy test tính đúng đắn. Mọi dòng phải là **PASS**, dòng cuối là `ALL PASS`.
   Dòng `first-goal stop ... not optimal (expected, not a failure)` là bình thường.
5. Chạy 4 benchmark: `cheap`, `costly`, `quality`, `pareto`. Mỗi cái mất vài phút đến
   khoảng 15 phút, trong lúc đó màn hình đứng yên. Cứ để chạy.
6. Vẽ biểu đồ và tạo `summary.md` (nếu có matplotlib).

Muốn chạy nhanh để thử trước: `PAIRS=1 REPS=1 ./run_all.sh thu_nghiem`
(kết quả này không dùng cho báo cáo).

## Bước 4: Gửi kết quả

Khi thấy dòng `Done. Send this file back: ...`, gửi lại file
**`results_<tên>.tar.gz`** trong thư mục `A2_Ex3_Parallel_AStar`.

## Nếu gặp lỗi

| Lỗi | Cách sửa |
|---|---|
| `$'\r': command not found` | File `.sh` bị đổi sang kiểu xuống dòng Windows. Chạy `git checkout -- run_all.sh` sau khi pull bản mới (đã có `.gitattributes`), hoặc `sed -i 's/\r$//' *.sh` |
| `g++: command not found` | Chưa cài compiler, hoặc không mở đúng cửa sổ **MSYS2 UCRT64** |
| `Permission denied` (Windows) | Smart App Control: dùng Cách A |
| `docker: error during connect` | Docker Desktop chưa chạy |
| Có dòng `FAIL` ở bước 4, hoặc `WRONG RESULT` trong benchmark | Gửi ngay toàn bộ thư mục `results/<tên>` kèm ảnh chụp màn hình |
| `no matplotlib` | Không sao: vẫn gửi file `.tar.gz`, biểu đồ sẽ được vẽ sau |
