package com.thucung.tram

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class HenGioTest {
    private val sang = HenGio(1, 7, 30, 3)
    private val toi = HenGio(6, 18, 5, 10, bat = false)

    @Test
    fun docDanhSachTramGuiVe() {
        val dong = listOf("[HEN] danh sach", "[HEN] 6 18:05 10 s TAT", "[HEN] 1 07:30 3 s BAT")
        val dangDoc = dong.fold(TrangThaiTram()) { t, d -> t.capNhat(d) }
        assertNull(dangDoc.lich)                                    // chưa nhận đủ thì chưa hiện
        assertEquals(listOf(sang, toi), dangDoc.capNhat("[HEN] het").lich)
    }

    @Test
    fun lichRongKhacVoiChuaBiet() {
        assertNull(TrangThaiTram().lich)
        assertEquals(emptyList<HenGio>(), TrangThaiTram().capNhat("[HEN] danh sach").capNhat("[HEN] het").lich)
    }

    @Test
    fun lenhGuiDi() {
        assertEquals("HEN 1 7 30 3 1", Lenh.datHen(sang).chuoi)
        assertEquals("HEN 6 18 5 10 0", Lenh.datHen(toi).chuoi)
        assertEquals("HEN 6 0 0 0 0", Lenh.xoaHen(6).chuoi)
        assertFalse(Lenh.XEM_LICH.daXong(listOf("[HEN] danh sach")))
        assertTrue(Lenh.XEM_LICH.daXong(listOf("[HEN] danh sach", "[HEN] het")))
    }

    @Test
    fun chonONho() {
        assertEquals(1, HenGio.chonO(emptyList(), 7, 0))
        assertEquals(2, HenGio.chonO(listOf(sang, toi), 12, 0))
        assertEquals(6, HenGio.chonO(listOf(sang, toi), 18, 5))     // trùng giờ: ghi đè
        val day = (1..6).map { HenGio(it, it, 0, 1) }
        assertNull(HenGio.chonO(day, 20, 0))
    }

    @Test
    fun denGioThiTramBan() {
        val t = TrangThaiTram().capNhat("[HEN] den gio 07:30")
        assertTrue(t.tramDangChoAn)
        assertFalse(t.capNhat("[XA] hat roi xuong: 5.0 g").tramDangChoAn)
        val canHong = t.capNhat("[XA] hat roi xuong: ? g")          // cân lỗi: vẫn cho ăn, không biết số gam
        assertFalse(canHong.tramDangChoAn)
        assertNull(canHong.lanXaGam)
    }
}
