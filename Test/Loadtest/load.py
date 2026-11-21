from locust import HttpUser, task, tag, between

#class Admin(HttpUser):
#    fixed_count = 1
#    wait_time = between(3,7)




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