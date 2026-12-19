# frozen_string_literal: true

# just-the-docs reads page.last_modified_date for its "Page last modified" footer, but
# jekyll-last-modified-at sets page.last_modified_at, so copy it.
# page.date_published is the date of the first commit of the page, used by graph.jsonld.

Jekyll::Hooks.register :site, :pre_render do |site|
  (site.pages + site.documents).each do |item|
    item.data['last_modified_date'] ||= item.data['last_modified_at']
  end
  site.pages.each do |page|
    page.data['date_published'] ||= ActsGit.published(site.source, page.path)
  end
end
