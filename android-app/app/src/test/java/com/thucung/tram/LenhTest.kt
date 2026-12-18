package com.thucung.tram

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.LocalDateTime

class LenhTest {
    @Test
    fun chuoiLenhDungVoiSketch() {
        assertEquals("XA 3", Lenh.choAn(3).chuoi)
        assertEquals("BOM 10", Lenh.bom(99).chuoi)
        assertEquals("QUAY -1", Lenh.quay(-1).chuoi)
        assertEquals("CAL 200", Lenh.hieuChuan(200).chuoi)
        assertEquals("T 2026 12 10 16 30 0", Lenh.chinhGio(LocalDateTime.of(2026, 12, 10, 16, 30, 0)).chuoi)
    }

    @Test
    fun goiTinChiCoMotXuongDongOCuoi() {
        assertEquals("\nQUAY 1\n", Lenh.quay(1).goiTin)
    }

    @Test
    fun lenhTuNhap() {
        assertEquals(Lenh.DUNG, Lenh.tuNhap(" stop "))
        assertNull(Lenh.tuNhap("  "))
        assertNull(Lenh.tuNhap("MỞ CỬA"))
        assertNull(Lenh.tuNhap("A".repeat(31)))
    }

    @Test
    fun bietKhiNaoChayXong() {
        val xa = Lenh.choAn(1)
        val quayXong = "[DC] xong trong 1.3 s"
        assertFalse(xa.daXong(listOf("[DC] quay -512 buoc...", quayXong, "[CUA] DA DONG")))
        assertTrue(xa.daXong(listOf("[XA] hat roi xuong: 12.3 g")))
        assertTrue(xa.daXong(listOf("ERR: can dang loi")))

        assertFalse(Lenh.GO_KET.daXong(listOf(quayXong)))
        assertTrue(Lenh.GO_KET.daXong(listOf(quayXong, quayXong)))
    }
}
