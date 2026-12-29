"""Escape dismisses the names before the inspector.

Run with Playwright's Chromium installed and a fresh graph:

    ./build/sg load animals.sg examples/data/animals.txt
    ./build/sg serve animals.sg 8474
    uv run --with playwright==1.66.1 python tests/escape.py
"""

from playwright.sync_api import expect, sync_playwright


def main():
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch()
        page = browser.new_page()
        page.goto("http://localhost:8474/")
        search = page.get_by_role("combobox")
        inspector = page.locator("#inspector")

        def pick_fox():
            search.fill("Red")
            page.get_by_role("option", name="Red fox").click()
            expect(inspector.get_by_role("heading", level=2)).to_have_text("Red fox")

        pick_fox()
        search.fill("Rab")
        expect(page.get_by_role("option", name="Rabbit")).to_be_visible()
        search.press("ArrowDown")
        expect(search).to_have_attribute("aria-activedescendant", "name-0")
        search.press("Escape")
        expect(search).to_have_attribute("aria-expanded", "false")
        assert search.get_attribute("aria-activedescendant") is None
        expect(page.get_by_role("option")).to_have_count(0)
        expect(search).to_be_focused()
        expect(inspector).to_be_visible()

        search.press("Escape")
        expect(inspector).to_be_hidden()

        pick_fox()
        page.get_by_role("button", name="Close inspector").click()
        expect(inspector).to_be_hidden()
        browser.close()


if __name__ == "__main__":
    main()
