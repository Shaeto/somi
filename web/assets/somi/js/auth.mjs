class SomiAuth {
  #access_token;

  constructor(access_token) {
    this.#access_token = access_token;
  }

  beforeSend(xhr) {
    if (this.#access_token !== undefined && this.#access_token.length)
      xhr.setRequestHeader("Authorization", "Bearer " + this.#access_token);
  }

  get token() {
    return this.#access_token;
  }
}

export { SomiAuth };
