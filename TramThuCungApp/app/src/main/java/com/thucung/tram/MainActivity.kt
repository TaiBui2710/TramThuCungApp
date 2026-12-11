package com.thucung.tram

import android.Manifest
import android.annotation.SuppressLint
import android.app.TimePickerDialog
import android.bluetooth.BluetoothAdapter
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.os.Bundle
import android.provider.Settings
import android.text.InputType
import android.view.View
import android.view.inputmethod.EditorInfo
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.TextView
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.updatePadding
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import com.google.android.material.color.MaterialColors
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.snackbar.Snackbar
import com.thucung.tram.databinding.ActivityMainBinding
import com.thucung.tram.databinding.DongHenGioBinding
import kotlinx.coroutines.launch
import java.time.LocalDateTime
import java.time.LocalTime

class MainActivity : AppCompatActivity() {

    private lateinit var b: ActivityMainBinding
    private val vm: TramViewModel by viewModels()

    private val xinQuyen = registerForActivityResult(ActivityResultContracts.RequestPermission()) { duoc ->
        if (duoc) batDauKetNoi() else vm.bao(getString(R.string.can_quyen))
    }
    private val batBluetooth = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) {
        if (it.resultCode == RESULT_OK) chonThietBi()
    }
    private var banPhimDangMo = false
    private var lichDangVe: List<HenGio>? = null
    private val dongLich = mutableListOf<DongHenGioBinding>()

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)
        b = ActivityMainBinding.inflate(layoutInflater)
        setContentView(b.root)

        // Chừa chỗ cho thanh trạng thái, thanh điều hướng và bàn phím
        ViewCompat.setOnApplyWindowInsetsListener(b.goc) { v, insets ->
            val le = insets.getInsets(
                WindowInsetsCompat.Type.systemBars() or
                    WindowInsetsCompat.Type.displayCutout() or
                    WindowInsetsCompat.Type.ime()
            )
            v.updatePadding(le.left, le.top, le.right, le.bottom)

            // Đóng bàn phím thì bỏ con trỏ khỏi ô lệnh, nếu không Android sẽ kéo màn hình về ô đó
            // mỗi khi có số liệu mới
            val banPhim = insets.isVisible(WindowInsetsCompat.Type.ime())
            if (banPhimDangMo && !banPhim) b.oLenh.clearFocus()
            banPhimDangMo = banPhim
            WindowInsetsCompat.CONSUMED
        }

        ganNut()

        lifecycleScope.launch {
            repeatOnLifecycle(Lifecycle.State.STARTED) {
                launch { vm.manHinh.collect { ve(it) } }
                launch { vm.thongBao.collect { baoChu(it) } }
            }
        }
    }

    // ------------------------ GẮN LỆNH VÀO NÚT ------------------------
    private fun ganNut() {
        b.nutKetNoi.setOnClickListener {
            if (vm.manHinh.value.ketNoi == KetNoi.NGAT) batDauKetNoi() else vm.ngat()
        }
        b.nutDung.setOnClickListener { vm.dung() }
        b.nutCapNhat.setOnClickListener { vm.capNhat() }

        // Cho ăn
        b.thanhChoAn.addOnChangeListener { _, _, _ -> veThanhTruot() }
        b.nutChoAn.setOnClickListener { vm.gui(Lenh.choAn(b.thanhChoAn.value.toInt())) }

        b.nutThemGio.setOnClickListener { chonGio() }

        // Bơm nước
        b.thanhBom.addOnChangeListener { _, _, _ -> veThanhTruot() }
        b.nutBom.setOnClickListener { vm.gui(Lenh.bom(b.thanhBom.value.toInt())) }
        b.congTacTuBom.setOnClickListener {
            vm.gui(if (b.congTacTuBom.isChecked) Lenh.TU_BOM_BAT else Lenh.TU_BOM_TAT)
            // Công tắc chỉ đổi khi trạm xác nhận
            b.congTacTuBom.isChecked = vm.manHinh.value.tram.tuBom
        }
        b.nutMoKhoaBom.setOnClickListener { vm.gui(Lenh.MO_KHOA_BOM) }

        // Cửa và động cơ
        b.nutMoCua.setOnClickListener { vm.gui(Lenh.MO_CUA) }
        b.nutDongCua.setOnClickListener { vm.gui(Lenh.DONG_CUA) }
        b.nutGoKet.setOnClickListener { vm.giuKet() }
        b.nutQuayThuan.setOnClickListener { vm.gui(Lenh.quay(1)) }
        b.nutQuayNghich.setOnClickListener { vm.gui(Lenh.quay(-1)) }

        // Cân
        b.nutTruBi.setOnClickListener {
            MaterialAlertDialogBuilder(this)
                .setTitle(R.string.tru_bi)
                .setMessage(R.string.hoi_tru_bi)
                .setNegativeButton(R.string.huy, null)
                .setPositiveButton(R.string.tru_bi) { _, _ -> vm.gui(Lenh.TRU_BI) }
                .show()
        }
        b.nutHieuChuan.setOnClickListener { hoiHieuChuan() }

        // Đồng hồ và còi
        b.nutXemGio.setOnClickListener { vm.gui(Lenh.XEM_GIO) }
        b.nutDongBoGio.setOnClickListener { vm.gui(Lenh.chinhGio(LocalDateTime.now())) }
        b.nutNhietDo.setOnClickListener { vm.gui(Lenh.XEM_NHIET_DO) }
        b.nutCoi.setOnClickListener { vm.gui(Lenh.THU_COI) }

        // Nhật ký, lệnh tự gõ
        b.nutSaoChep.setOnClickListener { saoChepNhatKy() }
        b.nutGui.setOnClickListener { guiLenhTuGo() }
        b.oLenh.setOnEditorActionListener { _, hanhDong, _ ->
            val laGui = hanhDong == EditorInfo.IME_ACTION_SEND
            if (laGui) guiLenhTuGo()
            laGui
        }
    }

    private fun guiLenhTuGo() {
        val lenh = Lenh.tuNhap(b.oLenh.text.toString())
        if (lenh == null) {
            vm.bao(getString(R.string.lenh_sai))
        } else {
            vm.gui(lenh)
            b.oLenh.setText("")
            WindowCompat.getInsetsController(window, b.oLenh).hide(WindowInsetsCompat.Type.ime())
            b.oLenh.clearFocus()
        }
    }

    private fun saoChepNhatKy() {
        getSystemService(ClipboardManager::class.java)
            .setPrimaryClip(ClipData.newPlainText(getString(R.string.nhat_ky), b.txtNhatKy.text))
        vm.bao(getString(R.string.da_sao_chep))
    }

    // ------------------------- HẸN GIỜ CHO ĂN -------------------------
    private fun chonGio() {
        // Gợi ý giờ chẵn kế tiếp: nếu đặt đúng phút hiện tại thì trạm sẽ cho ăn ngay
        val gioToi = LocalTime.now().plusHours(1).hour
        TimePickerDialog(this, { _, gio, phut -> chonSoGiay(gio, phut) }, gioToi, 0, true).show()
    }

    private fun chonSoGiay(gio: Int, phut: Int) {
        val cacMuc = Array(10) { getString(R.string.giu_cua, it + 1) }
        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.chon_so_giay)
            .setItems(cacMuc) { _, i -> vm.themLich(gio, phut, i + 1) }
            .setNegativeButton(R.string.huy, null)
            .show()
    }

    /** Lịch nằm trên trạm nên chỉ xem và sửa được khi đã kết nối. */
    private fun veLich(ds: List<HenGio>?, daNoi: Boolean, ranh: Boolean) {
        datChu(b.txtChuaCoLich, getString(when {
            !daNoi -> R.string.lich_chua_noi
            ds == null -> R.string.lich_chua_doc
            else -> R.string.chua_co_lich
        }))
        b.txtChuaCoLich.visibility = if (ds.isNullOrEmpty()) View.VISIBLE else View.GONE
        if (ds != lichDangVe) {
            lichDangVe = ds
            veDongLich(ds.orEmpty())
        }
        b.nutThemGio.isEnabled = ranh && ds != null
        for (d in dongLich) {
            d.congTacLich.isEnabled = ranh
            d.nutXoaLich.isEnabled = ranh
        }
    }

    private fun veDongLich(ds: List<HenGio>) {
        dongLich.clear()
        b.khungLich.removeAllViews()
        for (h in ds) {
            val d = DongHenGioBinding.inflate(layoutInflater, b.khungLich, true)
            d.txtGio.text = h.chuGio
            d.txtGiay.text = getString(R.string.giu_cua, h.giay)
            d.congTacLich.isChecked = h.bat
            d.congTacLich.contentDescription = getString(R.string.bat_tat_lich, h.chuGio)
            d.congTacLich.setOnClickListener {
                vm.batTatLich(h, d.congTacLich.isChecked)
                d.congTacLich.isChecked = h.bat         // chỉ đổi khi trạm xác nhận
            }
            d.nutXoaLich.setOnClickListener { vm.xoaLich(h) }
            dongLich += d
        }
    }

    private fun hoiHieuChuan() {
        val o = EditText(this).apply {
            inputType = InputType.TYPE_CLASS_NUMBER
            hint = getString(R.string.so_gam)
        }
        val le = (24 * resources.displayMetrics.density).toInt()
        val khung = FrameLayout(this).apply {
            setPadding(le, 0, le, 0)
            addView(o)
        }
        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.hieu_chuan)
            .setMessage(R.string.hoi_hieu_chuan)
            .setView(khung)
            .setNegativeButton(R.string.huy, null)
            .setPositiveButton(R.string.hieu_chuan) { _, _ ->
                val gam = o.text.toString().toIntOrNull()
                if (gam != null && gam in 10..2000) vm.gui(Lenh.hieuChuan(gam))
                else vm.bao(getString(R.string.sai_so_gam))
            }
            .show()
    }

    // ---------------------------- KẾT NỐI ----------------------------
    /** Lần lượt: có Bluetooth? -> đủ quyền? -> đang bật? -> chọn thiết bị. */
    @SuppressLint("MissingPermission")
    private fun batDauKetNoi() {
        val adapter = vm.adapter
        when {
            adapter == null -> vm.bao(getString(R.string.khong_co_bluetooth))
            !KetNoiHC05.coQuyen(this) -> xinQuyen.launch(Manifest.permission.BLUETOOTH_CONNECT)
            !adapter.isEnabled -> batBluetooth.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE))
            else -> chonThietBi()
        }
    }

    @SuppressLint("MissingPermission")
    private fun chonThietBi() {
        val ds = KetNoiHC05.daGhepDoi(vm.adapter ?: return)
        val hop = MaterialAlertDialogBuilder(this).setTitle(R.string.chon_thiet_bi)
        if (ds.isEmpty()) {
            hop.setMessage(R.string.chua_ghep_doi)
            hop.setPositiveButton(R.string.mo_cai_dat) { _, _ -> moCaiDatBluetooth() }
        } else {
            val ten = ds.map { it.name ?: it.address }
            hop.setItems(ten.toTypedArray()) { _, i -> vm.ketNoi(ds[i].address, ten[i]) }
            hop.setNeutralButton(R.string.ghep_doi_moi) { _, _ -> moCaiDatBluetooth() }
        }
        hop.setNegativeButton(R.string.huy, null)
        hop.show()
    }

    private fun moCaiDatBluetooth() {
        startActivity(Intent(Settings.ACTION_BLUETOOTH_SETTINGS))
    }

    // ---------------------------- HIỂN THỊ ----------------------------
    private fun ve(m: ManHinh) {
        val t = m.tram
        val daNoi = m.ketNoi == KetNoi.DA_NOI
        val ranh = daNoi && m.lenhDangChay == null && !t.tramDangChoAn

        val ketNoi = when {
            m.ketNoi == KetNoi.NGAT -> getString(R.string.chua_ket_noi)
            m.ketNoi == KetNoi.DANG_NOI -> getString(R.string.dang_noi, m.tenThietBi)
            m.lenhDangChay != null -> getString(R.string.dang_chay, m.lenhDangChay)
            else -> getString(R.string.da_noi, m.tenThietBi)
        }
        datChu(b.txtKetNoi, ketNoi)
        datChu(b.nutKetNoi, getString(if (m.ketNoi == KetNoi.NGAT) R.string.ket_noi else R.string.ngat))

        val hat = t.hatPhanTram
        hien(b.txtHat, hat?.let { "$it %" }, hat != null && hat <= 20)
        hien(b.txtCan, t.canGam?.let { "$it g" }, false)
        val nuoc = when (t.batCan) {
            null -> null
            true -> "Cạn"
            false -> "Đủ"
        }
        hien(b.txtNuoc, nuoc?.let { if (t.mucNuoc != null) "$it (${t.mucNuoc})" else it }, t.batCan == true)
        hien(b.txtKhay, t.khayCoNuoc?.let { if (it) "Còn nước" else "Hết nước" }, t.khayCoNuoc == false)
        val bom = when {
            !daNoi -> null
            t.dangBom -> "Đang chạy"
            t.khoaBom -> "Bị khoá"
            t.tuBom -> "Tự động"
            else -> "Tắt"
        }
        hien(b.txtBom, bom, t.khoaBom)
        hien(b.txtCua, t.cuaMo?.let { if (it) "Đang mở" else "Đóng" }, t.cuaMo == true)

        datChu(b.txtLanTruoc, t.lanXaGam?.let { getString(R.string.lan_truoc, it) }.orEmpty())
        datChu(b.txtDongHo, listOfNotNull(t.gio, t.nhietDo?.let { "$it °C" }).joinToString("   "))
        datChu(b.txtNhatKy, m.nhatKy.joinToString("\n"))
        veThanhTruot()

        b.congTacTuBom.isChecked = t.tuBom
        val cacNut = listOf(
            b.nutCapNhat, b.nutChoAn, b.congTacTuBom, b.nutMoKhoaBom,
            b.nutMoCua, b.nutDongCua, b.nutGoKet, b.nutQuayThuan, b.nutQuayNghich,
            b.nutTruBi, b.nutHieuChuan,
            b.nutXemGio, b.nutDongBoGio, b.nutNhietDo, b.nutCoi, b.nutGui,
        )
        cacNut.forEach { it.isEnabled = ranh }
        b.nutBom.isEnabled = ranh && !t.khoaBom && !t.dangBom
        b.nutDung.isEnabled = daNoi
        veLich(t.lich, daNoi, ranh)
    }

    private fun veThanhTruot() {
        datChu(b.txtGiuCua, getString(R.string.giu_cua, b.thanhChoAn.value.toInt()))
        datChu(b.txtThoiGianBom, getString(R.string.thoi_gian_bom, b.thanhBom.value.toInt()))
    }

    /** Chỉ ghi khi chữ thật sự đổi, để màn hình không phải sắp xếp lại mỗi 5 giây. */
    private fun datChu(o: TextView, chu: String) {
        if (o.text.toString() != chu) o.text = chu
    }

    private fun hien(o: TextView, chu: String?, canhBao: Boolean) {
        datChu(o, chu ?: "–")
        o.setTextColor(
            if (canhBao) getColor(R.color.canh_bao)
            else MaterialColors.getColor(o, com.google.android.material.R.attr.colorOnSurface)
        )
    }

    private fun baoChu(chu: String) {
        Snackbar.make(b.goc, chu, Snackbar.LENGTH_LONG)
            .setAnchorView(b.nutDung)
            .setTextMaxLines(4)
            .show()
    }
}
