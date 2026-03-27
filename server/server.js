const express = require('express');
const cors = require('cors');
const axios = require('axios');

const app = express();
app.use(express.json()); // Để server đọc được dữ liệu JSON
app.use(cors());

// ==========================================
// CẤU HÌNH HỆ THỐNG
// ==========================================
// THAY ĐỊA CHỈ IP NÀY BẰNG IP CỦA CON ESP32 KHI NÓ KẾT NỐI WIFI
const ESP32_IP = "http://192.168.1.161"; 

// Database "Chạy bằng RAM" (Dùng object để lưu tạm giao dịch vì chưa có MySQL/SQL Server)
let transactions = {}; 

// ==========================================
// API 1: DÀNH CHO FRONTEND TẠO GIAO DỊCH
// ==========================================
app.post('/api/create-transaction', (req, res) => {
    const { price, duration_seconds } = req.body;
    
    // Sinh mã nội dung chuyển khoản ngẫu nhiên (VD: THUEXE8472)
    const transCode = "THUEXE" + Math.floor(1000 + Math.random() * 9000); 

    // Lưu vào Database tạm
    transactions[transCode] = {
        price: price,
        duration: duration_seconds,
        status: "PENDING" // Trạng thái: Đang chờ khách quét QR
    };

    console.log(`[SYSTEM] Đã tạo mã thanh toán mới: ${transCode}`);

    res.json({
        success: true,
        transCode: transCode,
        message: "Tạo mã thành công!"
    });
});

// ==========================================
// API 2: DÀNH CHO FRONTEND KIỂM TRA TRẠNG THÁI (POLLING)
// ==========================================
app.get('/api/check-status/:transCode', (req, res) => {
    const code = req.params.transCode;
    if (transactions[code]) {
        res.json({ success: true, status: transactions[code].status });
    } else {
        res.json({ success: false, message: "Không tìm thấy giao dịch này" });
    }
});

// ==========================================
// API 3: DÀNH CHO NGÂN HÀNG BÁO TIỀN VỀ (WEBHOOK)
// ==========================================
app.post('/api/webhook/bank', async (req, res) => {
    // Giả lập cấu trúc dữ liệu Ngân hàng/Casso gửi về
    const { amount, description } = req.body; 
    
    console.log(`\n[BANK] 🔔 Ting ting! Có tiền vào: ${amount}đ - Nội dung: ${description}`);

    // Trích xuất mã giao dịch từ nội dung chuyển khoản (VD: khách ghi "Nguyen Van A THUEXE8472")
    // Ở đây ta làm đơn giản là tìm xem mã có nằm trong description không
    let matchedCode = null;
    for (let code in transactions) {
        if (description.includes(code) && transactions[code].status === "PENDING") {
            matchedCode = code;
            break;
        }
    }

    if (matchedCode) {
        // Kiểm tra khách chuyển đủ tiền không?
        if (amount >= transactions[matchedCode].price) {
            console.log(`[SUCCESS] Đối soát thành công! Mã ${matchedCode} đã thanh toán đủ.`);
            transactions[matchedCode].status = "PAID"; // Cập nhật DB để Frontend biết

            // GỌI LỆNH XUỐNG ESP32 ĐỂ BẬT XE
            try {
                const sec = transactions[matchedCode].duration;
                console.log(`[IoT] Đang bắn lệnh BẬT XE ${sec} giây xuống ESP32...`);
                
                // Gọi API của con ESP32 y hệt như lúc nãy bạn gõ trên Web
                await axios.get(`${ESP32_IP}/set?s=${sec}`); 
                console.log("[IoT] ✅ ESP32 đã nhận lệnh, xe đang chạy!");
                
            } catch (error) {
                console.log("[ERROR] ❌ Không kết nối được với ESP32. Chắc rớt mạng WiFi rồi!");
            }
        } else {
            console.log(`[WARNING] Khách chuyển thiếu tiền! Yêu cầu: ${transactions[matchedCode].price}, Thực tế: ${amount}`);
        }
    } else {
        console.log("[WARNING] Tiền rác hoặc mã giao dịch đã hết hạn/không tồn tại.");
    }

    // Luôn phải trả về status 200 OK để Ngân hàng biết Server đã nhận, nếu không nó sẽ gửi lại liên tục
    res.status(200).json({ message: "Đã nhận Webhook" }); 
});

// Khởi động Server
const PORT = 3000;
app.listen(PORT, () => {
    console.log(`🚀 Server Backend đang chạy tại http://localhost:${PORT}`);
});