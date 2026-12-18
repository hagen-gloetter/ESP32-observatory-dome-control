.DEFAULT_GOAL := build
.PHONY: all install build test clean

PROJECT_DIR := firmware/kuppel-alpaca
PYTHON ?= python

ifeq ($(OS),Windows_NT)
VENV_PYTHON := .venv/Scripts/python.exe
else
VENV_PYTHON := .venv/bin/python
endif

all: build

install:
	$(PYTHON) -m venv .venv
	$(VENV_PYTHON) -m pip install --upgrade pip platformio
	$(VENV_PYTHON) -m platformio pkg install --project-dir $(PROJECT_DIR)

build:
	$(VENV_PYTHON) -m platformio run --project-dir $(PROJECT_DIR)

test:
	$(PYTHON) -m unittest discover -s tests -p "test_*.py"

clean:
	$(VENV_PYTHON) -m platformio run --project-dir $(PROJECT_DIR) -t clean