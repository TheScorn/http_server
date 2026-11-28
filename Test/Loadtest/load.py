from locust import HttpUser, task, tag, between

class Admin(HttpUser):
    fixed_count = 1
    wait_time = between(3,7)

    def on_start(self):
        response = self.client.post(
            "/",
            files={
                "login": (None, "admin"),
                "password": (None, "passwd")
            }
        )

        if response.status_code != 200:
            raise Exception(f"Login failed in Admin user, code {response.status_code}")

    @tag("GET")
    @task(1)
    def main_page(self):
            self.client.get("/main_page.html")
            self.client.get("/main_page_style.css")
            self.client.get("/main_page.js")

    @tag("GET")
    @task(3)
    def status_page(self):
        self.client.get("/status_page.html")
        self.client.get("/status_page_style.css")
        self.client.get("/status_page.js")

    @tag("GET")
    @task(2)
    def NAS_page(self):
        self.client.get("/NAS_page.html")
        self.client.get("/NAS_page_style.css")
        self.client.get("/NAS_page.js")




class Unauthenticated(HttpUser):
    weight = 3
    wait_time = between(2,4)

    @tag("GET")
    @task(3)
    def main_page(self):
        self.client.get("/main_page.html")
        self.client.get("/main_page_style.css")
        self.client.get("/main_page.js")

    @tag("GET")
    @task(1)
    def login_page(self):
        self.client.get("/login_page.html")
        self.client.get("/login_page_style.css")
        self.client.get("/login_page.js")


class Authenticated(HttpUser):
    weight = 7
    wait_time = between(1,3)

    def on_start(self):
        response = self.client.post(
            "/",
            files={
                "login": (None, "thescorn"),
                "password": (None, "3084")
            }
        )
    
        if response.status_code != 200:
            raise Exception(f"Login failed in standard user user, code {response.status_code}")

    @tag("GET")
    @task(3)
    def main_page(self):
        self.client.get("/main_page.html")
        self.client.get("/main_page_style.css")
        self.client.get("/main_page.js")

    @tag("GET")
    @task(7)
    def NAS_page(self):
        self.client.get("/NAS_page.html")
        self.client.get("/NAS_page_style.css")
        self.client.get("/NAS_page.js")

    