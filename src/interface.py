import customtkinter as ctk
import subprocess, os, tempfile, threading, re, time

ctk.set_appearance_mode("dark")
ctk.set_default_color_theme("blue")

# Binary name is platform-dependent (miniquery on Linux/macOS, miniquery.exe on Windows).
# Resolved relative to the project root (this script lives in src/, so go up one level).
_PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
_EXE_NAME = "miniquery.exe" if os.name == "nt" else "miniquery"
EXE = os.path.join(_PROJECT_ROOT, _EXE_NAME)


# ───────────────────────── DATASETS ─────────────────────────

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


class MiniQueryApp(ctk.CTk):
    def __init__(self):
        super().__init__()
        self.title("MiniQuery — Query Interpreter")
        self.geometry("1100x700")
        self.minsize(900, 600)
        self.configure(fg_color="#0f1117")

        self._build_fonts()
        self._build_layout()

    # ───────────────────────── FONTS ─────────────────────────
    def _build_fonts(self):
        self.font_title  = ctk.CTkFont("Segoe UI", 20, "bold")
        self.font_label  = ctk.CTkFont("Segoe UI", 15)
        self.font_small  = ctk.CTkFont("Segoe UI", 14)
        self.font_mono   = ctk.CTkFont("Consolas", 14)
        self.font_output = ctk.CTkFont("Consolas", 17)
        self.font_btn    = ctk.CTkFont("Segoe UI", 14, "bold")

    # ───────────────────────── LAYOUT ─────────────────────────
    def _build_layout(self):
        topbar = ctk.CTkFrame(self, fg_color="#161b27", height=52)
        topbar.pack(fill="x", side="top")
        topbar.pack_propagate(False)

        ctk.CTkLabel(topbar, text="⬡ MiniQuery",
                     font=self.font_title, text_color="#58a6ff").pack(side="left", padx=20)

        ctk.CTkLabel(topbar, text="Query Interpreter & Compiler Demo",
                     font=self.font_small, text_color="#8b949e").pack(side="left")

        main = ctk.CTkFrame(self, fg_color="transparent")
        main.pack(fill="both", expand=True)

        self._build_sidebar(main)

        center = ctk.CTkFrame(main, fg_color="transparent")
        center.pack(side="left", fill="both", expand=True)

        self._build_editor(center)
        self._build_output(center)

    # ───────────────────────── HELPERS ─────────────────────────
    def _get_examples(self):
        return PRODUCT_EXAMPLES if self.ds_var.get() == "products" else STUDENT_EXAMPLES

    def _get_errors(self):
        return PRODUCT_ERRORS if self.ds_var.get() == "products" else STUDENT_ERRORS

    # ───────────────────────── SIDEBAR ─────────────────────────
    def _build_sidebar(self, parent):
        sb = ctk.CTkFrame(parent, fg_color="#161b27", width=230)
        sb.pack(side="left", fill="y")

        self._sidebar_section(sb, "DATASET")

        self.ds_var = ctk.StringVar(value="students")

        for ds in ["students", "products"]:
            ctk.CTkRadioButton(
                sb,
                text=ds,
                variable=self.ds_var,
                value=ds,
                font=self.font_label,
                command=self._refresh_sidebar
            ).pack(anchor="w", padx=20, pady=3)

        self._sidebar_section(sb, "EXAMPLES")
        self.examples_frame = ctk.CTkFrame(sb, fg_color="transparent")
        self.examples_frame.pack(fill="x")

        self._sidebar_section(sb, "ERROR TESTS")
        self.errors_frame = ctk.CTkFrame(sb, fg_color="transparent")
        self.errors_frame.pack(fill="x")

        self._refresh_sidebar()

    def _sidebar_section(self, parent, title):
        ctk.CTkLabel(
            parent,
            text=title,
            font=ctk.CTkFont("Segoe UI", 12, "bold"),
            text_color="#484f58"
        ).pack(anchor="w", padx=16, pady=(16, 4))

    def _refresh_sidebar(self):
        for w in self.examples_frame.winfo_children():
            w.destroy()
        for w in self.errors_frame.winfo_children():
            w.destroy()

        for name, query in self._get_examples().items():
            ctk.CTkButton(
                self.examples_frame,
                text=name,
                font=self.font_small,
                command=lambda q=query: self._load_query(q)
            ).pack(fill="x", padx=10, pady=2)

        for name, query in self._get_errors().items():
            ctk.CTkButton(
                self.errors_frame,
                text=name,
                font=self.font_small,
                command=lambda q=query: self._load_query(q)
            ).pack(fill="x", padx=10, pady=2)

    # ───────────────────────── EDITOR ─────────────────────────
    def _build_editor(self, parent):
        frame = ctk.CTkFrame(parent)
        frame.pack(fill="both", expand=True)

        toolbar = ctk.CTkFrame(frame, fg_color="#161b27", height=42)
        toolbar.pack(fill="x")
        toolbar.pack_propagate(False)

        ctk.CTkLabel(toolbar, text="query.mq",
                     font=self.font_small, text_color="#8b949e").pack(side="left", padx=16)

        ctk.CTkButton(
            toolbar,
            text="▶ Run",
            font=self.font_btn,
            fg_color="#238636",
            hover_color="#2ea043",
            command=self._run_query
        ).pack(side="right", padx=8)

        self.editor = ctk.CTkTextbox(frame, font=self.font_mono)
        self.editor.pack(fill="both", expand=True)
        self.editor.insert("1.0", STUDENT_EXAMPLES["Basic SELECT"])

    # ───────────────────────── OUTPUT + PHASES ─────────────────────────
    def _build_output(self, parent):
        frame = ctk.CTkFrame(parent, height=260, fg_color="#161b27")
        frame.pack(fill="x", side="bottom")

        tabbar = ctk.CTkFrame(frame, fg_color="#0f1117")
        tabbar.pack(fill="x")

        ctk.CTkButton(tabbar, text="Output",
                      command=self._show_output).pack(side="left")

        ctk.CTkButton(tabbar, text="Phases",
                      command=self._show_phases).pack(side="left")

        self.output = ctk.CTkTextbox(frame, font=self.font_output)
        self.output.pack(fill="both", expand=True)
        self.output.configure(state="disabled")

        self.phases = ctk.CTkTextbox(frame, font=self.font_output)
        self.phases.pack(fill="both", expand=True)
        self.phases.pack_forget()

    def _show_phases(self):
        self.output.pack_forget()
        self.phases.pack(fill="both", expand=True)

    def _show_output(self):
        self.phases.pack_forget()
        self.output.pack(fill="both", expand=True)

    # ───────────────────────── OUTPUT HELPERS ─────────────────────────
    def _clean_output(self, text):
        return re.sub(r'\x1b\[[0-9;]*m', '', text).strip()

    def _write_output(self, text):
        self.output.configure(state="normal")
        self.output.delete("1.0", "end")

        if "error" in text.lower():
            formatted = f"\n❌ ERROR\n\n{text}\n"
        else:
            formatted = f"\n✅ RESULT\n\n{text}\n"

        self.output.insert("1.0", formatted)
        self.output.configure(state="disabled")

    # ───────────────────────── RUN ─────────────────────────
    def _load_query(self, query):
        self.editor.delete("1.0", "end")
        self.editor.insert("1.0", query)

    def _run_query(self):
        threading.Thread(target=self._execute, daemon=True).start()

    # ───────────────────────── ⭐ FIXED PHASE LOGIC HERE ─────────────────────────
    def _execute(self):
        query = self.editor.get("1.0", "end").strip()
        if not query:
            return

        self.phases.configure(state="normal")
        self.phases.delete("1.0", "end")
        self._show_phases()

        def step(name):
            self.phases.insert("end", f"{name}...\n")
            self.phases.update()

        def fail(phase, msg):
            self.phases.insert("end", f"❌ {phase} ERROR\n")
            self._write_output(msg)
            self._show_output()

        step("Tokenizing")
        time.sleep(0.3)

        step("Parsing")
        time.sleep(0.3)

        step("Executing")

        with tempfile.NamedTemporaryFile(mode='w', suffix='.mq', delete=False) as f:
            f.write(query)
            tmp = f.name

        dataset = self.ds_var.get()
        csv_path = os.path.join(_PROJECT_ROOT, "data", dataset + ".csv")

        try:
            result = subprocess.run(
                [EXE, tmp, "--csv", csv_path + ":" + dataset],
                capture_output=True, text=True, timeout=10
            )

            out = self._clean_output(result.stdout or result.stderr or "(no output)")
            low = out.lower()

            # ⭐ PHASE ERROR DETECTION
            if "lexical error" in low:
                fail("Tokenizing", out)
                return

            if "syntax error" in low:
                fail("Parsing", out)
                return

            if "semantic error" in low:
                fail("Executing", out)
                return

        except Exception as e:
            fail("Runtime", str(e))
            return

        finally:
            os.unlink(tmp)

        step("Done ✔")
        self._write_output(out)
        self._show_output()


if __name__ == "__main__":
    app = MiniQueryApp()
    app.mainloop()