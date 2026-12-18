package com.thucung.tram

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/** Các dòng mẫu lấy đúng theo định dạng in ra trong TramThuCung.ino (bản 17). */
class TrangThaiTramTest {
    private fun doc(vararg dong: String) = dong.fold(TrangThaiTram()) { t, d -> t.capNhat(d) }

    @Test
    fun dongSoLieuDayDu() {
        val t = doc("[CB] cach 7 cm | hat 55 % | can -12 g | nuoc 300 (DU) | phao CO | AUTO (chua hieu chuan)")
        assertEquals(7, t.khoangCachCm)
        assertEquals(55, t.hatPhanTram)
        assertEquals(-12, t.canGam)
        assertEquals(300, t.mucNuoc)
        assertEquals(false, t.batCan)
        assertEquals(true, t.khayCoNuoc)
        assertTrue(t.tuBom)
    }

    @Test
    fun dongSoLieuBiLoi() {
        val t = doc("[CB] cach LOI | can LOI | nuoc 90 (CAN) | phao HET")
        assertNull(t.khoangCachCm)
        assertNull(t.hatPhanTram)
        assertNull(t.canGam)
        assertEquals(true, t.batCan)
        assertEquals(false, t.khayCoNuoc)
        assertFalse(t.tuBom)
    }

    @Test
    fun camBienNgoaiBon() {
        val t = doc("[CB] cach 45 cm | hat ? (ngoai bon) | can 0 g | nuoc 500 (DU) | phao CO")
        assertEquals(45, t.khoangCachCm)
        assertNull(t.hatPhanTram)
        assertEquals(0, t.canGam)
    }

    @Test
    fun bomVaKhoa() {
        assertTrue(doc("[BOM] BAT 3 s").dangBom)
        assertFalse(doc("[BOM] BAT 3 s", "[BOM] TAT - HET GIO - chay 3.0 s - phao nhieu 0 lan").dangBom)
        assertTrue(doc("[BOM] DANG KHOA (go MOKHOA)").khoaBom)
        assertFalse(doc("[BOM] DANG KHOA (go MOKHOA)", "OK: DA MO KHOA BOM").khoaBom)
    }

    @Test
    fun choAnVaNut() {
        assertTrue(doc("[NUT] giu 812 ms").tramDangChoAn)
        assertFalse(doc("[NUT] giu 3500 ms").tramDangChoAn)
        val t = doc("[NUT] giu 812 ms", "[XA] hat roi xuong: 12.3 g")
        assertFalse(t.tramDangChoAn)
        assertEquals(12.3f, t.lanXaGam!!, 0.001f)
    }

    @Test
    fun dongHoVaCan() {
        assertEquals("10/12/2026 16:30:00", doc("[RTC] 10/12/2026 16:30:00").gio)
        assertEquals(27.25f, doc("[RTC] nhiet do 27.25 C").nhietDo!!, 0.001f)
        assertEquals(12, doc("[CAN] 12 g (le: 11.8) | tho 84211 | bi 79000 | he so 420.00").canGam)
    }
}
