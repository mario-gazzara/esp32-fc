.DEFAULT_GOAL := help

# Il codice sta in src/: lo diciamo a Python esplicitamente. Su macOS, Python
# 3.14 ignora i .pth "nascosti" del venv, e con loro l'installazione del progetto.
export PYTHONPATH := src
.PHONY: help install dev lint format typecheck imports test check

help: ## Mostra questo aiuto
	@grep -hE '^[a-z-]+:.*?## ' $(MAKEFILE_LIST) | awk 'BEGIN{FS=":.*?## "}{printf "  \033[36m%-10s\033[0m %s\n", $$1, $$2}'

install: ## Installa le dipendenze (runtime + dev)
	uv sync --extra dev

dev: ## Avvia l'API su :8200, si riavvia a ogni modifica
	uv run uvicorn app.main:app --app-dir src --reload --reload-dir src --port 8200 \
		--timeout-graceful-shutdown 1

lint: ## Ruff: lint + controllo formattazione
	uv run ruff check .
	uv run ruff format --check .

format: ## Ruff: formatta e corregge
	uv run ruff format .
	uv run ruff check --fix .

typecheck: ## pyright strict (lo stesso motore di Pylance)
	uv run pyright

imports: ## Controlla i confini tra le parti (.importlinter)
	uv run lint-imports

test: ## pytest
	uv run pytest

check: lint typecheck imports test ## Tutto: da lanciare prima di un commit
