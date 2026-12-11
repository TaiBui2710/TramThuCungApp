package com.thucung.tram

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.text.InputType
import android.view.inputmethod.EditorInfo
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.TextView
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.updatePadding
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import com.google.android.material.color.MaterialColors
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.snackbar.Snackbar
import com.thucung.tram.databinding.ActivityMainBinding
import kotlinx.coroutines.launch
import java.time.LocalDateTime

class MainActivity : AppCompatActivity() {

    private lateinit var b: ActivityMainBinding
    private val vm: TramViewModel by viewModels()

    private val xinQuyen = registerForActivityResult(ActivityResultContracts.RequestPermission()) { duoc ->
        if (duoc) batDauKetNoi() else vm.bao(getString(R.string.can_quyen))
    }
    private val batBluetooth = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) {
        if (it.resultCode == RESULT_OK) chonThietBi()
    }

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
        b.nutCapNhat.setOnClickListener { vm.gui(Lenh.DO_CAM_BIEN) }

        // Cho ăn
        b.thanhChoAn.addOnChangeListener { _, _, _ -> veThanhTruot() }
        b.nutChoAn.setOnClickListener { vm.gui(Lenh.choAn(b.thanhChoAn.value.toInt())) }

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
        b.nutGoKet.setOnClickListener { vm.gui(Lenh.GO_KET) }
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

        // Lệnh tự gõ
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
            !coQuyen() -> xinQuyen.launch(Manifest.permission.BLUETOOTH_CONNECT)
            !adapter.isEnabled -> batBluetooth.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE))
            else -> chonThietBi()
        }
    }

    private fun coQuyen(): Boolean {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) return true      // Android 11 trở xuống: không cần hỏi
        val q = ContextCompat.checkSelfPermission(this, Manifest.permission.BLUETOOTH_CONNECT)
        return q == PackageManager.PERMISSION_GRANTED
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
        val ranh = daNoi && m.lenhDangChay == null && !t.nutDangChoAn

        b.txtKetNoi.text = when {
            m.ketNoi == KetNoi.NGAT -> getString(R.string.chua_ket_noi)
            m.ketNoi == KetNoi.DANG_NOI -> getString(R.string.dang_noi, m.tenThietBi)
            m.lenhDangChay != null -> getString(R.string.dang_chay, m.lenhDangChay)
            else -> getString(R.string.da_noi, m.tenThietBi)
        }
        b.nutKetNoi.setText(if (m.ketNoi == KetNoi.NGAT) R.string.ket_noi else R.string.ngat)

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

        b.txtLanTruoc.text = t.lanXaGam?.let { getString(R.string.lan_truoc, it) }.orEmpty()
        b.txtDongHo.text = listOfNotNull(t.gio, t.nhietDo?.let { "$it °C" }).joinToString("   ")
        b.txtNhatKy.text = m.nhatKy.joinToString("\n")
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
    }

    private fun veThanhTruot() {
        b.txtGiuCua.text = getString(R.string.giu_cua, b.thanhChoAn.value.toInt())
        b.txtThoiGianBom.text = getString(R.string.thoi_gian_bom, b.thanhBom.value.toInt())
    }

    private fun hien(o: TextView, chu: String?, canhBao: Boolean) {
        o.text = chu ?: "–"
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
