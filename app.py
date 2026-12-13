"""
Student Attendance Tracker
Frontend: Streamlit (this file)
Backend : C program (attendance.c), called through subprocess

Run:
    pip install streamlit pandas
    streamlit run app.py
(gcc must be installed so the C program can be compiled automatically.)
"""

import os
import subprocess
from datetime import date
from io import StringIO

import pandas as pd
import streamlit as st

BASE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(BASE, "attendance.c")
EXE = os.path.join(BASE, "attendance.exe" if os.name == "nt" else "attendance")
MIN_PERCENT = 75  # attendance below this is flagged as a shortage


# ---------- C backend helpers ----------

def ensure_compiled():
    """Compile attendance.c if the executable is missing or out of date."""
    if os.path.exists(EXE) and os.path.getmtime(EXE) >= os.path.getmtime(SRC):
        return
    try:
        result = subprocess.run(["gcc", SRC, "-o", EXE], capture_output=True, text=True)
    except FileNotFoundError:
        st.error("gcc was not found. Install a C compiler (e.g. MinGW on Windows) and rerun.")
        st.stop()
    if result.returncode != 0:
        st.error("Compilation failed:")
        st.code(result.stderr)
        st.stop()


def run_c(*args):
    """Run the C program with the given arguments and return its printed output."""
    result = subprocess.run([EXE, *args], capture_output=True, text=True, cwd=BASE)
    return result.stdout.strip()


def to_df(output, columns):
    if not output or output.startswith("ERROR"):
        return pd.DataFrame(columns=columns)
    return pd.read_csv(StringIO(output), names=columns, dtype=str)


def show_result(message):
    if message.startswith("ERROR"):
        st.error(message.replace("ERROR: ", ""))
    else:
        st.success(message.replace("OK: ", ""))


def get_students():
    return to_df(run_c("students"), ["Roll", "Name"])


# ---------- Pages ----------

def page_add():
    st.header("Add student")
    with st.form("add_form", clear_on_submit=True):
        roll = st.text_input("Roll number")
        name = st.text_input("Name")
        submitted = st.form_submit_button("Add student")
    if submitted:
        roll, name = roll.strip(), name.strip()
        if not roll or not name:
            st.error("Roll number and name are required.")
        elif not roll.isalnum():
            st.error("Roll number must contain only letters and digits.")
        else:
            show_result(run_c("add", roll, name))

    students = get_students()
    if not students.empty:
        st.subheader("Registered students")
        st.dataframe(students, hide_index=True, use_container_width=True)


def page_mark():
    st.header("Mark attendance")
    students = get_students()
    if students.empty:
        st.info("Add students first.")
        return

    day = st.date_input("Date", value=date.today())
    day_str = day.isoformat()

    # pre-fill with any attendance already saved for this date
    saved = to_df(run_c("report", day_str), ["Roll", "Name", "Status"])
    saved_map = dict(zip(saved["Roll"], saved["Status"]))

    with st.form("mark_form"):
        choices = {}
        for _, row in students.iterrows():
            default = 1 if saved_map.get(row["Roll"]) == "A" else 0
            choices[row["Roll"]] = st.radio(
                f"{row['Roll']} - {row['Name']}",
                ["Present", "Absent"],
                index=default,
                horizontal=True,
                key=f"att_{day_str}_{row['Roll']}",
            )
        submitted = st.form_submit_button("Save attendance")

    if submitted:
        errors = 0
        for roll, status in choices.items():
            out = run_c("mark", day_str, roll, "P" if status == "Present" else "A")
            if out.startswith("ERROR"):
                errors += 1
        if errors:
            st.error(f"{errors} record(s) could not be saved.")
        else:
            st.success(f"Attendance saved for {day_str}")


def page_report():
    st.header("Daily report")
    day = st.date_input("Date", value=date.today(), key="report_date")
    df = to_df(run_c("report", day.isoformat()), ["Roll", "Name", "Status"])
    if df.empty:
        st.info("No students registered yet.")
        return

    df["Status"] = df["Status"].map({"P": "Present", "A": "Absent", "N": "Not marked"})
    c1, c2, c3, c4 = st.columns(4)
    c1.metric("Total", len(df))
    c2.metric("Present", int((df["Status"] == "Present").sum()))
    c3.metric("Absent", int((df["Status"] == "Absent").sum()))
    c4.metric("Not marked", int((df["Status"] == "Not marked").sum()))

    st.dataframe(df, hide_index=True, use_container_width=True)
    st.download_button(
        "Download CSV", df.to_csv(index=False), f"attendance_{day.isoformat()}.csv", "text/csv"
    )


def page_summary():
    st.header("Attendance summary")
    df = to_df(run_c("summary"), ["Roll", "Name", "Present", "Total"])
    if df.empty:
        st.info("No students registered yet.")
        return

    df["Present"] = df["Present"].astype(int)
    df["Total"] = df["Total"].astype(int)
    df["Percentage"] = (df["Present"] / df["Total"].where(df["Total"] > 0) * 100).round(1)
    df["Percentage"] = df["Percentage"].fillna(0.0)
    df["Status"] = df.apply(
        lambda r: "No data" if r["Total"] == 0
        else ("OK" if r["Percentage"] >= MIN_PERCENT else "Shortage"),
        axis=1,
    )

    c1, c2 = st.columns(2)
    c1.metric("Students", len(df))
    c2.metric(f"Below {MIN_PERCENT}%", int((df["Status"] == "Shortage").sum()))

    st.dataframe(df, hide_index=True, use_container_width=True)
    st.bar_chart(df.set_index("Name")["Percentage"])


def page_delete():
    st.header("Delete student")
    students = get_students()
    if students.empty:
        st.info("No students to delete.")
        return

    options = [f"{r['Roll']} - {r['Name']}" for _, r in students.iterrows()]
    pick = st.selectbox("Select student", options)
    sure = st.checkbox("I understand this also deletes their attendance records")
    if st.button("Delete", disabled=not sure):
        show_result(run_c("delete", pick.split(" - ")[0]))


# ---------- Main ----------

st.set_page_config(page_title="Attendance Tracker", layout="centered")
ensure_compiled()

st.title("Student Attendance Tracker")
page = st.sidebar.radio(
    "Menu", ["Add student", "Mark attendance", "Daily report", "Summary", "Delete student"]
)

{
    "Add student": page_add,
    "Mark attendance": page_mark,
    "Daily report": page_report,
    "Summary": page_summary,
    "Delete student": page_delete,
}[page]()
