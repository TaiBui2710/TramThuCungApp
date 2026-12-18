package com.thucung.tram

/**
 * Trạng thái của trạm, được dựng lại từ các dòng chữ Arduino gửi về. null = chưa biết / lỗi đo.
 */
data class TrangThaiTram(
    val khoangCachCm: Int? = null,
    val hatPhanTram: Int? = null,
    val canGam: Int? = null,
    val lanXaGam: Float? = null,
    val mucNuoc: Int? = null,
    val batCan: Boolean? = null,
    val khayCoNuoc: Boolean? = null,
    val tuBom: Boolean = false,
    val dangBom: Boolean = false,
    val khoaBom: Boolean = false,
    val cuaMo: Boolean? = null,
    val gio: String? = null,
    val nhietDo: Float? = null,
    /** Trạm đang tự cho ăn (bấm nút trên trạm hoặc đến giờ hẹn): Arduino bận nên chưa nhận lệnh. */
    val tramDangChoAn: Boolean = false,
    /** Lịch cho ăn lưu trên trạm. null = chưa đọc được, rỗng = chưa hẹn giờ nào. */
    val lich: List<HenGio>? = null,
    private val lichDangDoc: List<HenGio> = emptyList(),
) {
    /** Đọc một dòng Arduino gửi về và trả về trạng thái mới. */
    fun capNhat(dong: String): TrangThaiTram = when {
        dong.startsWith("=== TEST") -> TrangThaiTram(lich = lich)      // vừa khởi động lại, lịch còn trong EEPROM
        dong.startsWith("[CB]") -> docSoLieu(dong)

        dong.startsWith("[BOM] BAT") -> copy(dangBom = true)
        dong.startsWith("[BOM] TAT") -> copy(dangBom = false)
        dong.startsWith("[BOM] DANG KHOA") || dong.startsWith("[BOM] CANH BAO") -> copy(khoaBom = true)
        dong.startsWith("OK: DA MO KHOA BOM") || dong.startsWith("[NUT] mo khoa bom") -> copy(khoaBom = false)
        dong.startsWith("OK STOP") -> copy(dangBom = false, tramDangChoAn = false)
        dong.startsWith("OK: TU BOM BAT") -> copy(tuBom = true)
        dong.startsWith("OK: TU BOM TAT") -> copy(tuBom = false)

        dong.startsWith("[CUA] DA MO") || dong.startsWith("[CUA] dang mo roi") -> copy(cuaMo = true)
        dong.startsWith("[CUA] DA DONG") || dong.startsWith("[CUA] dang dong roi") -> copy(cuaMo = false)
        dong.startsWith("[XA] mo cua") -> copy(cuaMo = true)
        dong.startsWith("[XA] hat roi xuong") ->
            copy(lanXaGam = SO_LE.find(dong)?.value?.toFloatOrNull(), tramDangChoAn = false)
        dong.startsWith("ERR: can dang loi") -> copy(canGam = null, tramDangChoAn = false)

        dong.startsWith("[HEN] danh sach") -> copy(lichDangDoc = emptyList())
        dong.startsWith("[HEN] het") -> copy(lich = lichDangDoc.sortedBy { it.gio * 60 + it.phut })
        dong.startsWith("[HEN] den gio") -> copy(tramDangChoAn = true)
        dong.startsWith("[HEN]") -> HenGio.tuDong(dong)?.let { copy(lichDangDoc = lichDangDoc + it) } ?: this

        dong.startsWith("[NUT] giu") -> {
            val ms = SO_NGUYEN.find(dong)?.value?.toLongOrNull() ?: 0
            copy(tramDangChoAn = ms in 500..2999)
        }

        dong.startsWith("[PHAO] ->") || dong.startsWith("Phao (da loc)") ||
            dong.startsWith("Phao luc khoi dong") -> copy(khayCoNuoc = "CON NUOC" in dong)
        dong.startsWith("[NUOC] -> BAT CAN") -> copy(batCan = true)
        dong.startsWith("[NUOC] -> BAT DAY") -> copy(batCan = false)
        dong.startsWith("[NUOC] gia tri") -> copy(
            mucNuoc = SO_NGUYEN.find(dong)?.value?.toIntOrNull(),
            batCan = "bat CAN" in dong,
        )

        dong.startsWith("[CAN] LOI") -> copy(canGam = null)
        dong.startsWith("[CAN]") -> copy(canGam = CAN_LENH.find(dong)?.groupValues?.get(1)?.toIntOrNull() ?: canGam)

        dong.startsWith("[RTC] nhiet do") -> copy(nhietDo = SO_LE.find(dong)?.value?.toFloatOrNull())
        dong.startsWith("[RTC]") -> copy(gio = dong.removePrefix("[RTC]").trim())
        else -> this
    }

    /** "[CB] cach 7 cm | hat 55 % | can 12 g | nuoc 300 (DU) | phao CO | AUTO" */
    private fun docSoLieu(dong: String) = copy(
        khoangCachCm = CACH.find(dong)?.groupValues?.get(1)?.toIntOrNull(),
        hatPhanTram = HAT.find(dong)?.groupValues?.get(1)?.toIntOrNull(),
        canGam = CAN.find(dong)?.groupValues?.get(1)?.toIntOrNull(),
        mucNuoc = NUOC.find(dong)?.groupValues?.get(1)?.toIntOrNull() ?: mucNuoc,
        batCan = NUOC.find(dong)?.let { it.groupValues[2] == "CAN" } ?: batCan,
        khayCoNuoc = PHAO.find(dong)?.let { it.groupValues[1] == "CO" } ?: khayCoNuoc,
        tuBom = "| AUTO" in dong,
        tramDangChoAn = false,        // còn gửi số liệu = vòng lặp Arduino đang chạy bình thường
    )

    companion object {
        private val CACH = Regex("""cach (\d+) cm""")
        private val HAT = Regex("""hat (\d+) %""")
        private val CAN = Regex("""\| can (-?\d+) g""")
        private val CAN_LENH = Regex("""^\[CAN\] (-?\d+) g""")
        private val NUOC = Regex("""nuoc (\d+) \((CAN|DU)\)""")
        private val PHAO = Regex("""phao (CO|HET)""")
        private val SO_NGUYEN = Regex("""\d+""")
        private val SO_LE = Regex("""-?\d+(\.\d+)?""")

        /** Những dòng cần báo nổi bật cho người dùng. */
        fun canhBao(dong: String): String? = when {
            dong.startsWith("[HEN] den gio") -> "Đến giờ hẹn, trạm đang cho ăn"
            dong.startsWith("[HAT] CANH BAO: HET HAT") -> "Bồn đã hết hạt!"
            dong.startsWith("[HAT] CANH BAO: SAP HET") -> "Bồn sắp hết hạt"
            dong.startsWith("[PHAO] -> HET NUOC") -> "Khay chứa đã hết nước!"
            dong.startsWith("[BOM] CANH BAO") -> "Bơm chạy mà nước không lên: bơm đã bị khoá. Kiểm tra ống rồi bấm Mở khoá bơm."
            dong.startsWith("[CAN] LOI") -> "Cân bị lỗi: kiểm tra dây HX711"
            dong.startsWith("[NUT] CANH BAO") -> "Nút nhấn trên trạm bị kẹt"
            dong.startsWith("=== TEST") -> "Trạm vừa khởi động lại"
            else -> null
        }
    }
}
