import customtkinter as ctk
import subprocess, os, tempfile, threading, re, time, csv, sys
from tkinter import ttk

# ────────────────────────── THEME ──────────────────────────
ctk.set_appearance_mode("dark")
ctk.set_default_color_theme("blue")

# Palette
BG_DEEP      = "#0d1117"
BG_PANEL     = "#161b22"
BG_ELEVATED  = "#1c2128"
BG_HOVER     = "#242a33"
BORDER       = "#30363d"
FG_PRIMARY   = "#e6edf3"
FG_MUTED     = "#8b949e"
FG_DIM       = "#484f58"
ACCENT       = "#58a6ff"
ACCENT_HOVER = "#79b8ff"
SUCCESS      = "#3fb950"
WARN         = "#d29922"
DANGER       = "#f85149"
TAG_NT       = "#79c0ff"
TAG_T        = "#ffa657"
TAG_EPS      = "#f85149"

# ────────────────────────── PATHS ──────────────────────────
# os.path.realpath résout les symlinks et donne un chemin absolu stable
# quel que soit le répertoire courant au moment du lancement.
_PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.realpath(__file__)))
_EXE_NAME = "miniquery.exe" if os.name == "nt" else "miniquery"
EXE = os.path.join(_PROJECT_ROOT, _EXE_NAME)
DATA_DIR = os.path.join(_PROJECT_ROOT, "data")

DATASETS = ["students", "products"]

# ────────────────────────── EXAMPLES ──────────────────────────
STUDENT_EXAMPLES = {
    "Basic SELECT":     "SELECT name, grade FROM students WHERE age > 20",
    "All columns":      "SELECT * FROM students",
    "With variable":    "LET x = 20\nSELECT name FROM students WHERE age > x",
    "Arithmetic":       "SELECT name, age + 1 FROM students",
    "Logical AND":      "SELECT name FROM students WHERE age > 18 AND grade > 10",
}
PRODUCT_EXAMPLES = {
    "Basic SELECT":     "SELECT product, price FROM products WHERE price > 50",
    "All products":     "SELECT * FROM products",
    "Filter price":     "SELECT product FROM products WHERE price < 100",
    "Discount calc":    "SELECT product, price - 10 FROM products",
    "AND filter":       "SELECT product FROM products WHERE price > 20 AND stock > 0",
}
STUDENT_ERRORS = {
    "Lexical error":   "SELECT name FROM students WHERE age @ 20",
    "Syntax error":    "SELECT FROM WHERE students",
    "Semantic error":  "SELECT unknown_col FROM students",
}
PRODUCT_ERRORS = {
    "Lexical error":   "SELECT name FROM products WHERE price @ 20",
    "Syntax error":    "SELECT FROM WHERE products",
    "Semantic error":  "SELECT unknown_col FROM products",
}

ANSI_RE = re.compile(r"\x1b\[[0-9;]*m")


def strip_ansi(s: str) -> str:
    return ANSI_RE.sub("", s)


def read_csv(path):
    with open(path, newline="") as f:
        return list(csv.reader(f))


# ────────────────────────── MAIN APP ──────────────────────────
class MiniQueryApp(ctk.CTk):
    def __init__(self):
        super().__init__()
        self.title("MiniQuery — Query Interpreter")
        self.geometry("1280x780")
        self.minsize(1100, 680)
        self.configure(fg_color=BG_DEEP)

        self._build_fonts()
        self._apply_ttk_style()

        self.current_page = None
        self.pages = {}
        self._grammar_text_cached = None
        self._firstfollow_text_cached = None

        self._build_topbar()
        self._build_shell()

        # Validate environment and preload grammar
        self.after(100, self._startup_checks)

        self.show_page("query")

    # ────────── FONTS ──────────
    def _build_fonts(self):
        self.f_title  = ctk.CTkFont("Segoe UI", 20, "bold")
        self.f_h2     = ctk.CTkFont("Segoe UI", 16, "bold")
        self.f_body   = ctk.CTkFont("Segoe UI", 14)
        self.f_small  = ctk.CTkFont("Segoe UI", 13)
        self.f_micro  = ctk.CTkFont("Segoe UI", 11, "bold")
        self.f_mono   = ctk.CTkFont("Consolas", 14)
        self.f_mono_l = ctk.CTkFont("Consolas", 15)
        self.f_btn    = ctk.CTkFont("Segoe UI", 13, "bold")

    def _apply_ttk_style(self):
        style = ttk.Style()
        try:
            style.theme_use("clam")
        except Exception:
            pass
        style.configure(
            "Mini.Treeview",
            background=BG_ELEVATED,
            foreground=FG_PRIMARY,
            fieldbackground=BG_ELEVATED,
            borderwidth=0,
            rowheight=28,
            font=("Consolas", 12),
        )
        style.configure(
            "Mini.Treeview.Heading",
            background=BG_PANEL,
            foreground=ACCENT,
            relief="flat",
            font=("Segoe UI", 12, "bold"),
        )
        style.map(
            "Mini.Treeview",
            background=[("selected", "#264f78")],
            foreground=[("selected", FG_PRIMARY)],
        )
        style.map(
            "Mini.Treeview.Heading",
            background=[("active", BG_HOVER)],
        )

    # ────────── TOPBAR ──────────
    def _build_topbar(self):
        bar = ctk.CTkFrame(self, fg_color=BG_PANEL, corner_radius=0, height=56)
        bar.pack(fill="x", side="top")
        bar.pack_propagate(False)

        left = ctk.CTkFrame(bar, fg_color="transparent")
        left.pack(side="left", padx=20)
        ctk.CTkLabel(left, text="⬡", font=ctk.CTkFont("Segoe UI", 26, "bold"),
                     text_color=ACCENT).pack(side="left", padx=(0, 10))
        ctk.CTkLabel(left, text="MiniQuery",
                     font=self.f_title, text_color=FG_PRIMARY).pack(side="left")
        ctk.CTkLabel(left, text="  ·  Query Interpreter & Compiler Playground",
                     font=self.f_small, text_color=FG_MUTED).pack(side="left")

        right = ctk.CTkFrame(bar, fg_color="transparent")
        right.pack(side="right", padx=20)
        self.status_dot = ctk.CTkLabel(right, text="●", text_color=FG_DIM,
                                       font=ctk.CTkFont("Segoe UI", 18, "bold"))
        self.status_dot.pack(side="left", padx=(0, 6))
        self.status_label = ctk.CTkLabel(right, text="initialising…",
                                         text_color=FG_MUTED, font=self.f_small)
        self.status_label.pack(side="left")

    # ────────── SHELL (sidebar + content stack) ──────────
    def _build_shell(self):
        shell = ctk.CTkFrame(self, fg_color=BG_DEEP)
        shell.pack(fill="both", expand=True)

        self._build_sidebar(shell)

        self.content = ctk.CTkFrame(shell, fg_color=BG_DEEP)
        self.content.pack(side="left", fill="both", expand=True, padx=(0, 0))

        # Create pages
        self.pages["query"]    = QueryPage(self.content, self)
        self.pages["data"]     = DataPage(self.content, self)
        self.pages["grammar"]  = GrammarPage(self.content, self)
        self.pages["sets"]     = FirstFollowPage(self.content, self)

    def _build_sidebar(self, parent):
        sb = ctk.CTkFrame(parent, fg_color=BG_PANEL, width=230, corner_radius=0)
        sb.pack(side="left", fill="y")
        sb.pack_propagate(False)

        self._section_header(sb, "WORKSPACE")

        self.nav_buttons = {}
        for key, label, icon in [
            ("query",   "Query",          "⚡"),
            ("data",    "Data Tables",    "📊"),
            ("grammar", "Grammar",        "📘"),
            ("sets",    "FIRST / FOLLOW", "🔤"),
        ]:
            btn = ctk.CTkButton(
                sb,
                text=f"  {icon}   {label}",
                font=self.f_body,
                anchor="w",
                height=40,
                corner_radius=8,
                fg_color="transparent",
                hover_color=BG_HOVER,
                text_color=FG_PRIMARY,
                command=lambda k=key: self.show_page(k),
            )
            btn.pack(fill="x", padx=12, pady=2)
            self.nav_buttons[key] = btn

        # Footer
        footer = ctk.CTkFrame(sb, fg_color="transparent")
        footer.pack(side="bottom", fill="x", padx=12, pady=16)
        ctk.CTkLabel(footer, text="MiniQuery v1.0",
                     font=self.f_micro, text_color=FG_DIM).pack(anchor="w")
        ctk.CTkLabel(footer, text=f"bin: {os.path.basename(EXE)}",
                     font=self.f_micro, text_color=FG_DIM).pack(anchor="w")

    def _section_header(self, parent, text):
        ctk.CTkLabel(parent, text=text, font=self.f_micro,
                     text_color=FG_DIM).pack(anchor="w", padx=20, pady=(20, 8))

    # ────────── NAV ──────────
    def show_page(self, key):
        if self.current_page == key:
            return
        for k, btn in self.nav_buttons.items():
            if k == key:
                btn.configure(fg_color=BG_ELEVATED, text_color=ACCENT)
            else:
                btn.configure(fg_color="transparent", text_color=FG_PRIMARY)
        for k, page in self.pages.items():
            if k == key:
                page.pack(fill="both", expand=True)
                page.on_show()
            else:
                page.pack_forget()
        self.current_page = key

    # ────────── STATUS ──────────
    def set_status(self, text, kind="info"):
        colors = {"info": FG_MUTED, "ok": SUCCESS, "warn": WARN, "err": DANGER}
        dot = {"info": FG_DIM, "ok": SUCCESS, "warn": WARN, "err": DANGER}
        self.status_dot.configure(text_color=dot.get(kind, FG_DIM))
        self.status_label.configure(text=text, text_color=colors.get(kind, FG_MUTED))

    # ────────── STARTUP CHECKS ──────────
    def _startup_checks(self):
        missing = []
        if not os.path.isfile(EXE):
            missing.append(f"binary missing: {EXE}  (run `make` in project root)")
        for ds in DATASETS:
            p = os.path.join(DATA_DIR, ds + ".csv")
            if not os.path.isfile(p):
                missing.append(f"CSV missing: {p}")
        if missing:
            self.set_status("setup incomplete", "err")
            self.pages["query"].show_setup_error(missing)
        else:
            self.set_status(f"ready · {os.path.relpath(EXE, os.getcwd())}", "ok")

    # ────────── GRAMMAR / FIRST-FOLLOW (lazy) ──────────
    def get_grammar_and_firstfollow(self):
        if self._grammar_text_cached is not None:
            return self._grammar_text_cached, self._firstfollow_text_cached
        if not os.path.isfile(EXE):
            return ("", "[binary not built — run `make`]")
        # The binary requires a query file. Use a trivial one.
        # We also pass --csv with an existing dataset so the executor doesn't
        # abort before printing grammar/first-follow output to stderr.
        with tempfile.NamedTemporaryFile(mode="w", suffix=".mq", delete=False) as f:
            f.write("LET __probe = 1\n")
            tmp = f.name
        # Pick the first available CSV to satisfy the executor
        probe_csv = None
        for ds in DATASETS:
            p = os.path.join(DATA_DIR, ds + ".csv")
            if os.path.isfile(p):
                probe_csv = f"{p}:{ds}"
                break
        try:
            cmd = [EXE, tmp, "--grammar", "--first-follow"]
            if probe_csv:
                cmd += ["--csv", probe_csv]
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=10)
            # Grammar + FF are printed to stderr
            text = strip_ansi(r.stderr or "")
        finally:
            try: os.unlink(tmp)
            except Exception: pass

        # Split at "PREMIER (FIRST) sets" marker
        idx = text.find("PREMIER (FIRST) sets")
        if idx == -1:
            self._grammar_text_cached = text.strip()
            self._firstfollow_text_cached = ""
        else:
            self._grammar_text_cached = text[:idx].strip()
            self._firstfollow_text_cached = text[idx:].strip()
        return self._grammar_text_cached, self._firstfollow_text_cached


# ────────────────────────── PAGE BASE ──────────────────────────
class Page(ctk.CTkFrame):
    def __init__(self, parent, app):
        super().__init__(parent, fg_color=BG_DEEP)
        self.app = app

    def on_show(self):
        pass


# ────────────────────────── QUERY PAGE ──────────────────────────
class QueryPage(Page):
    def __init__(self, parent, app):
        super().__init__(parent, app)

        root = ctk.CTkFrame(self, fg_color="transparent")
        root.pack(fill="both", expand=True, padx=24, pady=20)

        # Header
        ctk.CTkLabel(root, text="Query",
                     font=app.f_h2, text_color=FG_PRIMARY).pack(anchor="w")
        ctk.CTkLabel(root, text="Write MiniQuery code, pick a dataset, run.",
                     font=app.f_small, text_color=FG_MUTED).pack(anchor="w", pady=(2, 14))

        self.setup_error_box = None

        # Config row: dataset + examples
        config = ctk.CTkFrame(root, fg_color=BG_PANEL, corner_radius=10)
        config.pack(fill="x", pady=(0, 14))

        ctk.CTkLabel(config, text="DATASET", font=app.f_micro,
                     text_color=FG_DIM).pack(side="left", padx=(16, 8))
        self.ds_var = ctk.StringVar(value="students")
        self.ds_seg = ctk.CTkSegmentedButton(
            config, values=DATASETS, variable=self.ds_var,
            font=app.f_body, height=32, command=self._on_dataset_change,
        )
        self.ds_seg.pack(side="left", padx=(0, 24), pady=10)

        ctk.CTkLabel(config, text="EXAMPLE", font=app.f_micro,
                     text_color=FG_DIM).pack(side="left", padx=(0, 8))
        self.example_menu = ctk.CTkOptionMenu(
            config, values=list(STUDENT_EXAMPLES.keys()),
            command=self._load_example, font=app.f_body,
            fg_color=BG_ELEVATED, button_color=BG_ELEVATED,
            button_hover_color=BG_HOVER, dropdown_fg_color=BG_ELEVATED,
        )
        self.example_menu.set("Basic SELECT")
        self.example_menu.pack(side="left", padx=(0, 10), pady=10)

        ctk.CTkLabel(config, text="ERROR TEST", font=app.f_micro,
                     text_color=FG_DIM).pack(side="left", padx=(14, 8))
        self.err_menu = ctk.CTkOptionMenu(
            config, values=["—"] + list(STUDENT_ERRORS.keys()),
            command=self._load_error, font=app.f_body,
            fg_color=BG_ELEVATED, button_color=BG_ELEVATED,
            button_hover_color=BG_HOVER, dropdown_fg_color=BG_ELEVATED,
        )
        self.err_menu.set("—")
        self.err_menu.pack(side="left", padx=(0, 10), pady=10)

        self.run_btn = ctk.CTkButton(
            config, text="▶  Run", font=app.f_btn, height=36,
            fg_color=SUCCESS, hover_color="#2ea043",
            command=self._run_query, width=110,
        )
        self.run_btn.pack(side="right", padx=14, pady=10)

        # Editor card
        editor_card = ctk.CTkFrame(root, fg_color=BG_PANEL, corner_radius=10)
        editor_card.pack(fill="both", expand=True, pady=(0, 14))

        header = ctk.CTkFrame(editor_card, fg_color="transparent", height=36)
        header.pack(fill="x", padx=14, pady=(10, 0))
        header.pack_propagate(False)
        ctk.CTkLabel(header, text="query.mq",
                     font=app.f_small, text_color=FG_MUTED).pack(side="left")
        self.line_count = ctk.CTkLabel(header, text="1 line",
                                       font=app.f_small, text_color=FG_DIM)
        self.line_count.pack(side="right")

        self.editor = ctk.CTkTextbox(
            editor_card, font=app.f_mono_l,
            fg_color=BG_ELEVATED, text_color=FG_PRIMARY,
            border_width=0, corner_radius=6,
        )
        self.editor.pack(fill="both", expand=True, padx=14, pady=(6, 14))
        self.editor.insert("1.0", STUDENT_EXAMPLES["Basic SELECT"])
        self.editor.bind("<KeyRelease>", self._update_line_count)

        # Bottom panel: Output / Phases tabs
        bottom = ctk.CTkFrame(root, fg_color=BG_PANEL, corner_radius=10, height=260)
        bottom.pack(fill="x")
        bottom.pack_propagate(False)

        tabs = ctk.CTkFrame(bottom, fg_color="transparent", height=38)
        tabs.pack(fill="x", padx=10, pady=(8, 0))
        tabs.pack_propagate(False)

        self.tab_buttons = {}
        for key, lbl in [("output", "Output"), ("phases", "Phases")]:
            b = ctk.CTkButton(tabs, text=lbl, font=app.f_btn, height=30,
                              fg_color="transparent", hover_color=BG_HOVER,
                              text_color=FG_MUTED, width=90,
                              command=lambda k=key: self._show_tab(k))
            b.pack(side="left", padx=2)
            self.tab_buttons[key] = b

        self.tab_content = ctk.CTkFrame(bottom, fg_color="transparent")
        self.tab_content.pack(fill="both", expand=True, padx=10, pady=(6, 10))

        self.output = ctk.CTkTextbox(
            self.tab_content, font=app.f_mono,
            fg_color=BG_ELEVATED, text_color=FG_PRIMARY,
            border_width=0, corner_radius=6,
        )
        self.output.configure(state="disabled")

        self.phases = ctk.CTkTextbox(
            self.tab_content, font=app.f_mono,
            fg_color=BG_ELEVATED, text_color=FG_PRIMARY,
            border_width=0, corner_radius=6,
        )
        self.phases.configure(state="disabled")

        self._show_tab("output")
        self._update_line_count()

    # ---- Events ----
    def on_show(self):
        self.editor.focus_set()

    def _update_line_count(self, *_):
        text = self.editor.get("1.0", "end")
        # get("1.0","end") ajoute toujours un \n final → on strip avant de compter
        lines = max(1, text.rstrip("\n").count("\n") + 1)
        self.line_count.configure(text=f"{lines} line" + ("s" if lines != 1 else ""))

    def _on_dataset_change(self, _):
        ds = self.ds_var.get()
        ex = STUDENT_EXAMPLES if ds == "students" else PRODUCT_EXAMPLES
        er = STUDENT_ERRORS if ds == "students" else PRODUCT_ERRORS
        self.example_menu.configure(values=list(ex.keys()))
        self.example_menu.set(list(ex.keys())[0])
        self.err_menu.configure(values=["—"] + list(er.keys()))
        self.err_menu.set("—")
        self._load_example(list(ex.keys())[0])

    def _load_example(self, name):
        ex = STUDENT_EXAMPLES if self.ds_var.get() == "students" else PRODUCT_EXAMPLES
        if name in ex:
            self.editor.delete("1.0", "end")
            self.editor.insert("1.0", ex[name])
            self._update_line_count()
            self.err_menu.set("—")

    def _load_error(self, name):
        if name == "—":
            return
        er = STUDENT_ERRORS if self.ds_var.get() == "students" else PRODUCT_ERRORS
        if name in er:
            self.editor.delete("1.0", "end")
            self.editor.insert("1.0", er[name])
            self._update_line_count()

    def _show_tab(self, key):
        for k, b in self.tab_buttons.items():
            if k == key:
                b.configure(text_color=ACCENT, fg_color=BG_ELEVATED)
            else:
                b.configure(text_color=FG_MUTED, fg_color="transparent")
        if key == "output":
            self.phases.pack_forget()
            self.output.pack(fill="both", expand=True)
        else:
            self.output.pack_forget()
            self.phases.pack(fill="both", expand=True)

    def show_setup_error(self, errors):
        if self.setup_error_box is not None:
            return
        self.setup_error_box = ctk.CTkFrame(self, fg_color="#3d1414",
                                             corner_radius=8, border_width=1,
                                             border_color=DANGER)
        self.setup_error_box.pack(fill="x", padx=24, pady=(0, 10))
        ctk.CTkLabel(self.setup_error_box, text="⚠ Setup issues detected",
                     font=self.app.f_h2, text_color=DANGER).pack(
            anchor="w", padx=14, pady=(10, 4))
        for e in errors:
            ctk.CTkLabel(self.setup_error_box, text=" • " + e,
                         font=self.app.f_small, text_color=FG_PRIMARY,
                         anchor="w", justify="left").pack(anchor="w", padx=14)
        ctk.CTkLabel(self.setup_error_box,
                     text="Fix the above, then restart the app.",
                     font=self.app.f_small, text_color=FG_MUTED).pack(
            anchor="w", padx=14, pady=(4, 10))

    # ---- Output writers ----
    def _write_output(self, text, success=True):
        self.output.configure(state="normal")
        self.output.delete("1.0", "end")
        header = "✅  RESULT" if success else "❌  ERROR"
        self.output.insert("1.0", f"{header}\n\n{text}\n")
        self.output.configure(state="disabled")

    def _phase_line(self, text):
        self.phases.configure(state="normal")
        self.phases.insert("end", text + "\n")
        self.phases.see("end")
        self.phases.configure(state="disabled")
        self.phases.update_idletasks()

    # ---- Run ----
    def _run_query(self):
        threading.Thread(target=self._execute, daemon=True).start()

    def _execute(self):
        query = self.editor.get("1.0", "end").strip()
        if not query:
            return

        # Pre-flight
        if not os.path.isfile(EXE):
            self._show_tab("output")
            self._write_output(f"binary not found: {EXE}\n"
                               f"Build it first with `make` in the project root.",
                               success=False)
            self.app.set_status("binary missing", "err")
            return

        dataset = self.ds_var.get()
        csv_path = os.path.join(DATA_DIR, dataset + ".csv")
        if not os.path.isfile(csv_path):
            self._show_tab("output")
            self._write_output(f"CSV not found: {csv_path}", success=False)
            self.app.set_status("CSV missing", "err")
            return

        # UI
        self.phases.configure(state="normal")
        self.phases.delete("1.0", "end")
        self.phases.configure(state="disabled")
        self._show_tab("phases")
        self.app.set_status("running…", "info")
        self.run_btn.configure(state="disabled", text="…")

        self._phase_line("▸ Lexical analysis (tokenising)")
        time.sleep(0.12)
        self._phase_line("▸ Syntactic analysis (parsing)")
        time.sleep(0.12)
        self._phase_line("▸ Semantic analysis + execution")

        with tempfile.NamedTemporaryFile(mode="w", suffix=".mq", delete=False) as f:
            f.write(query)
            tmp = f.name

        try:
            result = subprocess.run(
                [EXE, tmp, "--csv", csv_path + ":" + dataset],
                capture_output=True, text=True, timeout=10,
            )
            stdout = strip_ansi(result.stdout or "")
            stderr = strip_ansi(result.stderr or "")
            combined = (stdout + ("\n" if stdout and stderr else "") + stderr).strip() or "(no output)"
            low = combined.lower()

            if "lexical error" in low:
                self._phase_line("  ✗ failed at lexical phase")
                self._write_output(stderr or combined, success=False)
                self.app.set_status("lexical error", "err")
            elif "syntax error" in low:
                self._phase_line("  ✗ failed at syntactic phase")
                self._write_output(stderr or combined, success=False)
                self.app.set_status("syntax error", "err")
            elif "semantic error" in low or "runtime error" in low:
                self._phase_line("  ✗ failed at semantic/runtime phase")
                self._write_output(stderr or combined, success=False)
                self.app.set_status("semantic error", "err")
            elif result.returncode != 0:
                self._phase_line(f"  ✗ binary returned code {result.returncode}")
                self._write_output(combined, success=False)
                self.app.set_status(f"exit {result.returncode}", "err")
            else:
                self._phase_line("  ✓ done")
                self._write_output(stdout or "(no result rows)", success=True)
                self.app.set_status("ok", "ok")
                self.after(400, lambda: self._show_tab("output"))
        except subprocess.TimeoutExpired:
            self._phase_line("  ✗ timeout")
            self._write_output("timeout: query took longer than 10s", success=False)
            self.app.set_status("timeout", "err")
        except Exception as e:
            self._phase_line(f"  ✗ exception: {e}")
            self._write_output(str(e), success=False)
            self.app.set_status("error", "err")
        finally:
            try: os.unlink(tmp)
            except Exception: pass
            self.run_btn.configure(state="normal", text="▶  Run")


# ────────────────────────── DATA PAGE ──────────────────────────
class DataPage(Page):
    def __init__(self, parent, app):
        super().__init__(parent, app)

        root = ctk.CTkFrame(self, fg_color="transparent")
        root.pack(fill="both", expand=True, padx=24, pady=20)

        ctk.CTkLabel(root, text="Data Tables",
                     font=app.f_h2, text_color=FG_PRIMARY).pack(anchor="w")
        ctk.CTkLabel(root, text="Preview of the CSV files loaded at runtime.",
                     font=app.f_small, text_color=FG_MUTED).pack(anchor="w", pady=(2, 14))

        # Dataset selector
        top = ctk.CTkFrame(root, fg_color=BG_PANEL, corner_radius=10)
        top.pack(fill="x")
        ctk.CTkLabel(top, text="DATASET", font=app.f_micro,
                     text_color=FG_DIM).pack(side="left", padx=(16, 8), pady=10)
        self.ds_var = ctk.StringVar(value="students")
        ctk.CTkSegmentedButton(
            top, values=DATASETS, variable=self.ds_var,
            font=app.f_body, height=32, command=self._reload,
        ).pack(side="left", padx=(0, 16), pady=10)

        self.info = ctk.CTkLabel(top, text="", font=app.f_small, text_color=FG_MUTED)
        self.info.pack(side="left", padx=10, pady=10)

        ctk.CTkButton(top, text="⟳", width=36, font=app.f_btn,
                      fg_color=BG_ELEVATED, hover_color=BG_HOVER,
                      command=self._reload).pack(side="right", padx=14, pady=10)

        # Table card
        self.card = ctk.CTkFrame(root, fg_color=BG_PANEL, corner_radius=10)
        self.card.pack(fill="both", expand=True, pady=(14, 0))

        self.tree_container = ctk.CTkFrame(self.card, fg_color=BG_ELEVATED,
                                            corner_radius=8)
        self.tree_container.pack(fill="both", expand=True, padx=14, pady=14)

        self.tree = None
        self._loaded_ds = None  # tracks which dataset is currently displayed
        self._build_tree()

    def on_show(self):
        # Reload uniquement si le dataset affiché a changé
        if self._loaded_ds != self.ds_var.get():
            self._reload()

    def _build_tree(self):
        if self.tree is not None:
            self.tree.destroy()
            for w in self.tree_container.winfo_children():
                w.destroy()
        self.tree = ttk.Treeview(self.tree_container, style="Mini.Treeview", show="headings")
        vsb = ttk.Scrollbar(self.tree_container, orient="vertical", command=self.tree.yview)
        self.tree.configure(yscrollcommand=vsb.set)
        self.tree.pack(side="left", fill="both", expand=True, padx=2, pady=2)
        vsb.pack(side="right", fill="y")

    def _reload(self, *_):
        ds = self.ds_var.get()
        path = os.path.join(DATA_DIR, ds + ".csv")
        if not os.path.isfile(path):
            self.info.configure(text=f"⚠ missing: {path}", text_color=DANGER)
            self._build_tree()
            self._loaded_ds = None
            return
        try:
            rows = read_csv(path)
        except Exception as e:
            self.info.configure(text=f"⚠ {e}", text_color=DANGER)
            return
        if not rows:
            self.info.configure(text="empty file", text_color=WARN)
            return

        header, *body = rows
        self.info.configure(
            text=f"{os.path.relpath(path, _PROJECT_ROOT)}  ·  {len(body)} rows  ·  {len(header)} columns",
            text_color=FG_MUTED,
        )

        self._build_tree()
        self.tree["columns"] = header
        for col in header:
            self.tree.heading(col, text=col)
            self.tree.column(col, anchor="w", width=140, stretch=True)

        for i, row in enumerate(body):
            tag = "odd" if i % 2 else "even"
            self.tree.insert("", "end", values=row, tags=(tag,))
        self.tree.tag_configure("even", background=BG_ELEVATED)
        self.tree.tag_configure("odd", background=BG_HOVER)
        self._loaded_ds = ds


# ────────────────────────── GRAMMAR PAGE ──────────────────────────
class GrammarPage(Page):
    def __init__(self, parent, app):
        super().__init__(parent, app)
        root = ctk.CTkFrame(self, fg_color="transparent")
        root.pack(fill="both", expand=True, padx=24, pady=20)

        ctk.CTkLabel(root, text="Grammar  (LL(1) form)",
                     font=app.f_h2, text_color=FG_PRIMARY).pack(anchor="w")
        ctk.CTkLabel(root,
                     text="Productions used by the parser, iteration rewritten as right-recursion + ε.",
                     font=app.f_small, text_color=FG_MUTED).pack(anchor="w", pady=(2, 14))

        card = ctk.CTkFrame(root, fg_color=BG_PANEL, corner_radius=10)
        card.pack(fill="both", expand=True)

        self.text = ctk.CTkTextbox(
            card, font=app.f_mono_l,
            fg_color=BG_ELEVATED, text_color=FG_PRIMARY,
            border_width=0, corner_radius=8, wrap="none",
        )
        self.text.pack(fill="both", expand=True, padx=14, pady=14)

        # tag colours (work on the underlying tk.Text)
        self._configure_tags()

    def _configure_tags(self):
        inner = self.text._textbox
        inner.tag_configure("nt",   foreground=TAG_NT)
        inner.tag_configure("term", foreground=TAG_T)
        inner.tag_configure("eps",  foreground=TAG_EPS)
        inner.tag_configure("hdr",  foreground=ACCENT, font=("Consolas", 15, "bold"))
        inner.tag_configure("arrow",foreground=FG_MUTED)

    def on_show(self):
        self.text.configure(state="normal")
        self.text.delete("1.0", "end")
        grammar, _ = self.app.get_grammar_and_firstfollow()
        if not grammar:
            self.text.insert("1.0", "(grammar unavailable — binary not built)")
        else:
            self._render(grammar)
        self.text.configure(state="disabled")

    # Lightweight coloriser: terminals are ALL_CAPS words, non-terminals
    # are CamelCase words (starts with uppercase followed by lowercase).
    def _render(self, text: str):
        inner = self.text._textbox
        term_re = re.compile(r"\b[A-Z][A-Z_0-9]+\b")
        nt_re   = re.compile(r"\b[A-Z][a-z][A-Za-z]*\b")
        for line in text.splitlines():
            start = inner.index("end-1c")
            if line.strip().startswith("Grammar") or set(line.strip()) <= set("-"):
                inner.insert("end", line + "\n", ("hdr",))
                continue
            inner.insert("end", line + "\n")
            end = inner.index("end-1c")
            # tag arrow
            arrow_idx = line.find("→")
            if arrow_idx != -1:
                pos = f"{start}+{arrow_idx}c"
                inner.tag_add("arrow", pos, f"{pos}+1c")
            # tag pipe
            pipe_idx = line.find("│")
            if pipe_idx != -1:
                pos = f"{start}+{pipe_idx}c"
                inner.tag_add("arrow", pos, f"{pos}+1c")
            # ε
            for m in re.finditer("ε", line):
                pos = f"{start}+{m.start()}c"
                inner.tag_add("eps", pos, f"{pos}+1c")
            # terminals
            for m in term_re.finditer(line):
                pos = f"{start}+{m.start()}c"
                end_pos = f"{start}+{m.end()}c"
                inner.tag_add("term", pos, end_pos)
            # non-terminals (overrides terminals where they overlap, but they don't)
            for m in nt_re.finditer(line):
                pos = f"{start}+{m.start()}c"
                end_pos = f"{start}+{m.end()}c"
                inner.tag_add("nt", pos, end_pos)


# ────────────────────────── FIRST / FOLLOW PAGE ──────────────────────────
class FirstFollowPage(Page):
    def __init__(self, parent, app):
        super().__init__(parent, app)
        root = ctk.CTkFrame(self, fg_color="transparent")
        root.pack(fill="both", expand=True, padx=24, pady=20)

        ctk.CTkLabel(root, text="PREMIER  /  SUIVANT Sets",
                     font=app.f_h2, text_color=FG_PRIMARY).pack(anchor="w")
        ctk.CTkLabel(root,
                     text="Computed from the grammar by fixed-point iteration (FIRST, then FOLLOW).",
                     font=app.f_small, text_color=FG_MUTED).pack(anchor="w", pady=(2, 14))

        self.notebook = ctk.CTkTabview(root, fg_color=BG_PANEL, corner_radius=10,
                                        segmented_button_fg_color=BG_ELEVATED,
                                        segmented_button_selected_color=ACCENT,
                                        segmented_button_selected_hover_color=ACCENT_HOVER)
        self.notebook.pack(fill="both", expand=True)

        self.tab_first  = self.notebook.add("FIRST")
        self.tab_follow = self.notebook.add("FOLLOW")
        self.tab_raw    = self.notebook.add("Raw")

        self.tree_first  = self._build_table(self.tab_first)
        self.tree_follow = self._build_table(self.tab_follow)

        self.raw_text = ctk.CTkTextbox(
            self.tab_raw, font=app.f_mono,
            fg_color=BG_ELEVATED, text_color=FG_PRIMARY,
            border_width=0, corner_radius=8, wrap="none",
        )
        self.raw_text.pack(fill="both", expand=True, padx=10, pady=10)

    def _build_table(self, parent):
        container = ctk.CTkFrame(parent, fg_color=BG_ELEVATED, corner_radius=8)
        container.pack(fill="both", expand=True, padx=10, pady=10)
        tree = ttk.Treeview(container, style="Mini.Treeview",
                            columns=("nt", "set"), show="headings")
        tree.heading("nt", text="Non-terminal")
        tree.heading("set", text="Set")
        tree.column("nt", width=180, anchor="w")
        tree.column("set", width=700, anchor="w", stretch=True)
        vsb = ttk.Scrollbar(container, orient="vertical", command=tree.yview)
        tree.configure(yscrollcommand=vsb.set)
        tree.pack(side="left", fill="both", expand=True, padx=2, pady=2)
        vsb.pack(side="right", fill="y")
        return tree

    def on_show(self):
        _, ff = self.app.get_grammar_and_firstfollow()
        if not ff:
            self.raw_text.configure(state="normal")
            self.raw_text.delete("1.0", "end")
            self.raw_text.insert("1.0", "(FIRST/FOLLOW unavailable — binary not built)")
            self.raw_text.configure(state="disabled")
            return

        first_rows, follow_rows = self._parse(ff)
        self._populate(self.tree_first, first_rows)
        self._populate(self.tree_follow, follow_rows)

        self.raw_text.configure(state="normal")
        self.raw_text.delete("1.0", "end")
        self.raw_text.insert("1.0", ff)
        self.raw_text.configure(state="disabled")

    @staticmethod
    def _parse(text):
        """Parse the textual output produced by first_follow.cpp into (first, follow)
        lists of (non_terminal, set_as_string)."""
        lines = text.splitlines()
        first_rows, follow_rows = [], []
        mode = None
        row_re = re.compile(r"^\s*(\w+)\s*:\s*\{(.*)\}\s*$")
        for ln in lines:
            if "PREMIER (FIRST)" in ln:
                mode = "first"; continue
            if "SUIVANT (FOLLOW)" in ln:
                mode = "follow"; continue
            m = row_re.match(ln)
            if not m or mode is None:
                continue
            nt, body = m.group(1), m.group(2).strip()
            pretty = "{ " + body + " }"
            (first_rows if mode == "first" else follow_rows).append((nt, pretty))
        return first_rows, follow_rows

    @staticmethod
    def _populate(tree, rows):
        for i in tree.get_children():
            tree.delete(i)
        for i, (nt, s) in enumerate(rows):
            tag = "odd" if i % 2 else "even"
            tree.insert("", "end", values=(nt, s), tags=(tag,))
        tree.tag_configure("even", background=BG_ELEVATED)
        tree.tag_configure("odd", background=BG_HOVER)


# ────────────────────────── ENTRY ──────────────────────────
if __name__ == "__main__":
    try:
        app = MiniQueryApp()
        app.mainloop()
    except KeyboardInterrupt:
        sys.exit(0)
