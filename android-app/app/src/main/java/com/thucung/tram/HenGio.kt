package com.thucung.tram

import java.util.Locale

/**
 * Một giờ cho ăn lưu trong EEPROM của trạm, lặp lại hằng ngày theo đồng hồ DS3231.
 * [o] = ô nhớ 1..6, [giay] = thời gian giữ cửa mở 1..10.
 */
data class HenGio(val o: Int, val gio: Int, val phut: Int, val giay: Int, val bat: Boolean = true) {

    val chuGio: String get() = String.format(Locale.ROOT, "%02d:%02d", gio, phut)

    companion object {
        /** Bằng SO_HEN trong TramThuCung.ino. */
        const val TOI_DA = 6

        private val DONG = Regex("""^\[HEN\] (\d+) (\d+):(\d+) (\d+) s (BAT|TAT)$""")

        /** Đọc dòng "[HEN] 1 07:30 3 s BAT". Trả về null nếu không đúng dạng. */
        fun tuDong(dong: String): HenGio? {
            val (o, gio, phut, giay, bat) = DONG.find(dong)?.destructured ?: return null
            return HenGio(o.toInt(), gio.toInt(), phut.toInt(), giay.toInt(), bat == "BAT")
        }

        /** Chọn ô để ghi: trùng giờ thì ghi đè đúng ô đó, không thì lấy ô trống. null = đã đủ 6 giờ. */
        fun chonO(ds: List<HenGio>, gio: Int, phut: Int): Int? =
            ds.find { it.gio == gio && it.phut == phut }?.o
                ?: (1..TOI_DA).firstOrNull { o -> ds.none { it.o == o } }
    }
}
