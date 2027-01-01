"""A result with rows but no nodes opens the Table tab.

Run with the animals graph served as in tests/escape.py:

    uv run --with playwright==1.66.1 python tests/query_tabs.py
"""

from playwright.sync_api import expect, sync_playwright


def check(page):
    query = page.get_by_role("textbox", name="Cypher query")
    graph = page.locator("#graph")
    table = page.locator("#table")
    graph_button = page.get_by_role("button", name="Graph", exact=True)
    rows = page.get_by_role("status")
    fox = "MATCH (n {name: 'Red fox'})"
    missing = "MATCH (n {name: 'No such animal'})"

    def run(text):
        query.fill(text)
        query.press("Control+Enter")

    expect(page.locator("#history button")).to_have_count(1)
    expect(graph).to_be_visible()
    run(f"{fox} RETURN count(n)")
    expect(table).to_be_visible()
    expect(table.get_by_role("cell")).to_have_text("1")
    expect(rows).to_have_text("1 row found.")
    expect(query).to_be_focused()

    # An answer with a node leaves the selected tab alone.
    run(f"{fox} RETURN n.name")
    expect(table.get_by_role("cell")).to_have_text("Red fox")
    expect(table).to_be_visible()
    graph_button.click()
    run(f"{fox} RETURN n.name, count(*)")
    expect(table.locator("td")).to_have_text(["Red fox", "1"])
    expect(graph).to_be_visible()

    # No matches are not a result row; an aggregate of zero is one.
    run(f"{missing} RETURN n.name")
    expect(rows).to_have_text("0 rows found.")
    expect(graph).to_be_visible()
    run(f"{missing} RETURN count(n)")
    expect(table).to_be_visible()
    expect(table.get_by_role("cell")).to_have_text("0")

    graph_button.click()
    run("MATCH (n RETURN n")
    expect(page.locator("#status.error")).to_be_visible()
    expect(graph).to_be_visible()
    run(f"EXPLAIN {fox} RETURN count(n)")
    expect(page.locator("#plan pre")).to_be_visible()


if __name__ == "__main__":
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch()
        page = browser.new_page()
        page.goto("http://localhost:8474/")
        check(page)
        browser.close()
