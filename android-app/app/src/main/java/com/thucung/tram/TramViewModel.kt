package com.thucung.tram

import android.app.Application
import android.bluetooth.BluetoothManager
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeoutOrNull
import java.io.IOException
import java.time.LocalDateTime

enum class KetNoi { NGAT, DANG_NOI, DA_NOI }

data class ManHinh(
    val ketNoi: KetNoi = KetNoi.NGAT,
    val tenThietBi: String = "",
    val tram: TrangThaiTram = TrangThaiTram(),
    val lenhDangChay: String? = null,
    val nhatKy: List<String> = emptyList(),      // dòng mới nhất ở đầu
)

/**
 * Giữ kết nối khi xoay màn hình và bảo đảm mỗi lúc chỉ có MỘT lệnh đang chạy
 * (Arduino Uno không nhận được lệnh qua SoftwareSerial khi đang bận quay động cơ hoặc đang gửi).
 */
class TramViewModel(app: Application) : AndroidViewModel(app) {

    val adapter = app.getSystemService(BluetoothManager::class.java)?.adapter
    private val hc05 = adapter?.let { KetNoiHC05(it) }

    private val _manHinh = MutableStateFlow(ManHinh())
    val manHinh = _manHinh.asStateFlow()

    private val _thongBao = MutableSharedFlow<String>(extraBufferCapacity = 16)
    val thongBao = _thongBao.asSharedFlow()

    private var viecKetNoi: Job? = null
    private var viecLenh: Job? = null
    private var hopThu: Channel<String>? = null      // các dòng trả về cho lệnh đang chạy
    private var tuNgat = false

    // ------------------------- KẾT NỐI -------------------------
    fun ketNoi(diaChi: String, ten: String) {
        val bt = hc05 ?: return
        if (viecKetNoi?.isActive == true) return
        tuNgat = false
        _manHinh.update { ManHinh(KetNoi.DANG_NOI, ten, nhatKy = it.nhatKy) }
        viecKetNoi = viewModelScope.launch {
            var daNoi = false
            try {
                bt.ketNoi(diaChi)
                daNoi = true
                ghi("--- Đã nối $ten ---")
                chaoTram()
                _manHinh.update { it.copy(ketNoi = KetNoi.DA_NOI) }
                bt.docMai(::nhanDong)
            } catch (e: IOException) {
                if (!tuNgat) bao(
                    if (daNoi) "Mất kết nối với trạm"
                    else "Không nối được $ten. Kiểm tra nguồn HC-05 và ngắt app / máy khác đang dùng nó."
                )
            } catch (e: SecurityException) {
                bao("Chưa cấp quyền Bluetooth (Thiết bị ở gần)")
            } finally {
                viecLenh?.cancel()
                bt.dong()
                _manHinh.update { ManHinh(nhatKy = it.nhatKy) }
                if (daNoi) ghi("--- Đã ngắt ---")
            }
        }
    }

    fun ngat() {
        tuNgat = true
        hc05?.dong()                    // làm connect() / read() đang chờ thoát ra
    }

    /** Vừa nối: kiểm tra trạm có trả lời không rồi lấy số liệu ngay, không chờ chu kỳ 5 giây. */
    private fun chaoTram() {
        viecLenh = viewModelScope.launch {
            delay(1500)                 // Arduino cần ~1 s để nhận ra chân STATE đổi mức
            (chay(Lenh.XIN_CHAO) ?: chay(Lenh.DO_CAM_BIEN) ?: docLich())?.let(::bao)
        }
    }

    // -------------------------- GỬI LỆNH -------------------------
    private fun dangBan() = viecLenh?.isActive == true || _manHinh.value.tram.tramDangChoAn

    private fun batDau(viec: suspend () -> String?) {
        if (_manHinh.value.ketNoi != KetNoi.DA_NOI) return bao("Chưa kết nối với trạm")
        if (dangBan()) return bao("Trạm đang bận, chờ xong rồi bấm lại")
        viecLenh = viewModelScope.launch { viec()?.let(::bao) }
    }

    fun gui(lenh: Lenh) {
        if (lenh == Lenh.DUNG) dung() else batDau { chay(lenh) }
    }

    /** Giũ hạt kẹt = bấm Quay +1/4 vòng, chờ quay xong, rồi bấm Quay -1/4 vòng. */
    fun giuKet() = batDau {
        val loi1 = chay(Lenh.quay(1))
        if (loi1 != null) {
            "Giũ hạt dừng ở bước 1. $loi1"          // chưa chắc đã quay đủ nên không quay ngược lại
        } else {
            chay(Lenh.quay(-1))?.let { "Giũ hạt dừng ở bước 2, cửa có thể đang lệch +¼ vòng. $it" }
        }
    }

    /** Đọc lại số liệu cảm biến và lịch cho ăn. */
    fun capNhat() = batDau { chay(Lenh.DO_CAM_BIEN) ?: docLich() }

    // ---------------------- LỊCH CHO ĂN (lưu trên trạm) ----------------------
    private suspend fun docLich(): String? {
        val loi = chay(Lenh.XEM_LICH) ?: return null
        return if ("lenh khong ro" in loi) "Trạm chưa có chức năng hẹn giờ: hãy nạp lại firmware TramThuCung.ino (bản 17 trở lên)" else loi
    }

    fun themLich(gio: Int, phut: Int, giay: Int) {
        val ds = _manHinh.value.tram.lich ?: return bao("Chưa đọc được lịch của trạm, hãy bấm Cập nhật")
        val o = HenGio.chonO(ds, gio, phut) ?: return bao("Trạm chỉ lưu được ${HenGio.TOI_DA} giờ, hãy xoá bớt")
        batDau {
            // Trạm cho ăn theo đồng hồ của nó, nên chỉnh đồng hồ đúng theo điện thoại trước
            chay(Lenh.chinhGio(LocalDateTime.now())) ?: chay(Lenh.datHen(HenGio(o, gio, phut, giay)))
        }
    }

    fun batTatLich(h: HenGio, bat: Boolean) = gui(Lenh.datHen(h.copy(bat = bat)))

    fun xoaLich(h: HenGio) = gui(Lenh.xoaHen(h.o))

    /** STOP: bỏ lệnh đang chờ, gửi ngay và gửi lại tới khi trạm xác nhận (gửi lặp STOP là vô hại). */
    fun dung() {
        if (_manHinh.value.ketNoi != KetNoi.DA_NOI) return bao("Chưa kết nối với trạm")
        val dangQuay = _manHinh.value.lenhDangChay?.startsWith("QUAY") == true
        viecLenh?.cancel()
        viecLenh = viewModelScope.launch {
            val ketQua = voiHopThu(Lenh.DUNG) { hop ->
                repeat(8) {
                    hc05?.gui(Lenh.DUNG.goiTin)
                    val xong = withTimeoutOrNull(2000) {
                        while (!hop.receive().startsWith("OK STOP")) Unit
                        true
                    }
                    if (xong == true) {
                        return@voiHopThu if (dangQuay) "Trạm đã dừng khi đang quay: kiểm tra lại vị trí cửa"
                        else "Trạm đã dừng"
                    }
                }
                "Trạm KHÔNG xác nhận lệnh dừng: hãy rút nguồn bơm / động cơ!"
            }
            ketQua?.let(::bao)
        }
    }

    /** Gửi một lệnh, chờ trạm nhận, chờ chạy xong. Trả về null nếu tốt, ngược lại là câu báo lỗi. */
    private suspend fun chay(lenh: Lenh): String? = voiHopThu(lenh) { hop ->
        val loiGui = guiCoXacNhan(lenh, hop)
        if (loiGui != null) return@voiHopThu loiGui

        val dong = mutableListOf<String>()
        val han = if (lenh.toiDaMs > 0) lenh.toiDaMs else 1500L
        val xong = withTimeoutOrNull(han) {
            while (!lenh.daXong(dong)) dong.add(hop.receive())
            true
        }
        val loi = dong.firstOrNull { it.startsWith("ERR") }
        when {
            loi != null -> "Trạm báo lỗi: ${loi.removePrefix("ERR:").trim()}"
            dong.any { it.startsWith("[DC] DUNG") } ->
                "Động cơ bị dừng giữa chừng khi chạy ${lenh.chuoi}: kiểm tra lại vị trí cửa"
            xong == null && lenh.toiDaMs > 0 -> "Chưa thấy trạm báo xong lệnh ${lenh.chuoi}"
            else -> null
        }
    }

    /**
     * Gửi và chờ tiếng vọng "> LENH". SoftwareSerial có lúc nhận sai ký tự, nên:
     *  - Trạm trả "ERR" mà không có tiếng vọng đúng = lệnh bị méo, CHƯA chạy -> gửi lại.
     *  - Trạm im lặng -> KHÔNG gửi lại, vì lệnh có thể vẫn nằm trong bộ đệm
     *    (gửi lại XA sẽ cho ăn hai lần). Chỉ gửi thêm '\n' phòng khi ký tự xuống dòng bị mất.
     */
    private suspend fun guiCoXacNhan(lenh: Lenh, hop: Channel<String>): String? {
        repeat(3) {
            hc05?.gui(lenh.goiTin)
            var meo = false
            var vongLa: String? = null
            for (lan in 0..1) {
                if (lan == 1) hc05?.gui("\n")
                while (true) {
                    val d = withTimeoutOrNull(if (meo) 800L else 2500L) { hop.receive() } ?: break
                    when {
                        d == lenh.tiengVong -> return null
                        d.startsWith("> ") -> vongLa = d.removePrefix("> ")
                        d.startsWith("ERR") -> { meo = true; vongLa = null }
                    }
                }
                if (vongLa != null) {
                    return "Trạm nhận sai lệnh thành \"$vongLa\". Kiểm tra trạm trước khi gửi lại."
                }
            }
            if (!meo) return "Trạm không phản hồi lệnh ${lenh.chuoi}. Kiểm tra trạm trước khi gửi lại."
        }
        return "Gửi ${lenh.chuoi} 3 lần đều bị nhiễu"
    }

    private suspend fun voiHopThu(lenh: Lenh, viec: suspend (Channel<String>) -> String?): String? {
        val hop = Channel<String>(Channel.UNLIMITED)
        hopThu = hop
        _manHinh.update { it.copy(lenhDangChay = lenh.chuoi) }
        ghi("<< ${lenh.chuoi}")
        return try {
            viec(hop)
        } catch (e: IOException) {
            "Gửi lệnh thất bại: mất kết nối"
        } finally {
            if (hopThu === hop) {           // lệnh STOP có thể đã thay thế lệnh này
                hopThu = null
                _manHinh.update { it.copy(lenhDangChay = null) }
            }
        }
    }

    // ------------------------ NHẬN DỮ LIỆU ------------------------
    private fun nhanDong(dong: String) {
        ghi(dong)
        _manHinh.update { it.copy(tram = it.tram.capNhat(dong)) }
        hopThu?.trySend(dong)
        TrangThaiTram.canhBao(dong)?.let(::bao)

        // Phòng khi trạm còn chạy firmware cũ (trước 11/12/2026): batBom() bật chân bơm TRƯỚC khi
        // kiểm tra khoá nên bơm chạy không giới hạn. Gửi STOP ngay để tắt chân D3.
        if (dong.startsWith("[BOM] DANG KHOA")) {
            bao("Bơm đang bị khoá, app gửi STOP để chắc chắn bơm đã tắt")
            dung()
        }
    }

    private fun ghi(dong: String) {
        _manHinh.update { it.copy(nhatKy = (listOf(dong) + it.nhatKy).take(60)) }
    }

    fun bao(chu: String) {
        _thongBao.tryEmit(chu)
    }

    override fun onCleared() {
        hc05?.dong()
    }
}
