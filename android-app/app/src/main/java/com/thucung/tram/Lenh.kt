package com.thucung.tram

import java.time.LocalDateTime

/**
 * Một câu lệnh gửi sang Arduino. Đây là toàn bộ các lệnh mà hàm xuLyLenh() trong firmware TramThuCung.ino hiểu.
 */
class Lenh private constructor(val chuoi: String) {

    private val ten = chuoi.substringBefore(' ')
    private val thamSo = chuoi.substringAfter(' ', "").toIntOrNull()

    /**
     * Arduino in lại "> LENH" ngay khi nhận đủ một dòng. Thấy dòng này = lệnh đã tới nơi.
     */
    val tiengVong = "> $chuoi"

    /**
     * Dữ liệu gửi qua HC-05.
     *  - '\n' ở ĐẦU: xoá ký tự rác còn sót trong bộ đệm của Arduino (dòng trống bị bỏ qua).
     *  - ĐÚNG MỘT '\n' ở cuối: nếu gửi thừa ký tự, Arduino thấy còn dữ liệu chờ
     *    và sẽ dừng động cơ giữa chừng (xem quayCo() với choDung = true).
     */
    val goiTin = "\n$chuoi\n"

    /** > 0: lệnh làm Arduino bận, phải chờ báo xong rồi mới gửi lệnh khác. */
    val toiDaMs: Long = when (ten) {
        "XA" -> (thamSo ?: 10) * 1000L + 12_000L
        "QUAY", "MO", "DONG", "GOKET", "TARE", "CAL" -> 15_000L
        "HEN" -> 4_000L
        else -> 0L
    }

    /** Dựa vào các dòng Arduino trả về sau tiếng vọng để biết lệnh đã chạy xong chưa. */
    fun daXong(dong: List<String>): Boolean {
        fun co(dau: String) = dong.any { it.startsWith(dau) }
        if (co("ERR")) return true
        return when (ten) {
            "XA" -> co("[XA] hat roi xuong")
            "QUAY" -> co("[DC] xong")
            "MO" -> co("[CUA] DA MO") || co("[CUA] dang mo roi")
            "DONG" -> co("[CUA] DA DONG") || co("[CUA] dang dong roi")
            // Cửa đang đóng: mở + đóng = 2 lần quay. Cửa đang mở: chỉ đóng lại.
            "GOKET" -> co("[CUA] DA DONG") || dong.count { it.startsWith("[DC] xong") } >= 2
            "TARE" -> co("OK TARE")
            "CAL" -> co("OK CAL")
            "HEN" -> co("[HEN] het")
            else -> dong.any { !it.startsWith("[CB]") }
        }
    }

    override fun equals(other: Any?) = other is Lenh && other.chuoi == chuoi
    override fun hashCode() = chuoi.hashCode()
    override fun toString() = chuoi

    companion object {
        private const val DAI_TOI_DA = 30        // Arduino cắt dòng ở 30 ký tự

        // ----- Cho ăn, cửa xả, động cơ -----
        /** Mở cửa, giữ [giay] giây (1..10), đóng cửa, báo số gam rơi xuống. */
        fun choAn(giay: Int) = Lenh("XA ${giay.coerceIn(1, 10)}")
        val MO_CUA = Lenh("MO")
        val DONG_CUA = Lenh("DONG")
        /** Giũ kiểu cũ có sẵn trong trạm: mở rồi đóng cửa. Nút Giũ hạt kẹt dùng TramViewModel.giuKet(). */
        val GO_KET = Lenh("GOKET")
        /** Quay [phanTu] x 1/4 vòng, từ -4 đến 4, khác 0. Số âm = quay nghịch. */
        fun quay(phanTu: Int): Lenh {
            require(phanTu != 0) { "QUAY 0 không hợp lệ" }
            return Lenh("QUAY ${phanTu.coerceIn(-4, 4)}")
        }

        // ----- Lịch cho ăn (TramThuCung.ino bản 17 trở lên). Trạm luôn trả về toàn bộ lịch sau mỗi lệnh -----
        val XEM_LICH = Lenh("HEN")
        fun datHen(h: HenGio) = Lenh("HEN ${h.o} ${h.gio} ${h.phut} ${h.giay} ${if (h.bat) 1 else 0}")
        fun xoaHen(o: Int) = Lenh("HEN $o 0 0 0 0")

        // ----- Bơm nước -----
        fun bom(giay: Int) = Lenh("BOM ${giay.coerceIn(1, 10)}")
        val TU_BOM_BAT = Lenh("AUTO")
        val TU_BOM_TAT = Lenh("PAUSE")
        val MO_KHOA_BOM = Lenh("MOKHOA")

        // ----- Dừng khẩn cấp: tắt bơm, đóng cửa, ngắt động cơ -----
        val DUNG = Lenh("STOP")

        // ----- Cảm biến -----
        val DO_CAM_BIEN = Lenh("KC")
        val XEM_NUOC = Lenh("NUOC")
        val XEM_PHAO = Lenh("PHAO")
        /** Đảo trạng thái bật / tắt việc tự gửi số liệu. */
        val TU_GUI_SO_LIEU = Lenh("XEM")

        // ----- Cân -----
        val XEM_CAN = Lenh("CAN")
        val TRU_BI = Lenh("TARE")
        fun hieuChuan(gam: Int) = Lenh("CAL ${gam.coerceIn(10, 2000)}")

        // ----- Đồng hồ, còi, kiểm tra kết nối -----
        val XEM_GIO = Lenh("TIME")
        val XEM_NHIET_DO = Lenh("TEMP")
        fun chinhGio(t: LocalDateTime) =
            Lenh("T ${t.year} ${t.monthValue} ${t.dayOfMonth} ${t.hour} ${t.minute} ${t.second}")
        val THU_COI = Lenh("BEEP")
        val XIN_CHAO = Lenh("HELLO")

        /** Lệnh người dùng tự gõ. Trả về null nếu rỗng, quá dài hoặc có dấu tiếng Việt. */
        fun tuNhap(chu: String): Lenh? {
            val c = chu.trim().uppercase()
            return if (c.isEmpty() || c.length > DAI_TOI_DA || c.any { it !in ' '..'~' }) null else Lenh(c)
        }
    }
}
